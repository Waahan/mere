#include "compiler.h"

#include <functional>
#include <charconv>
#include <limits>

#include "unordered_map.h"
#include "vector.h"
#include "object.h"

template<>
struct Hasher<std::string_view>
{
    HasherType operator()(std::string_view string)
    {
        Hash hash;
        for(char character : string)
            hash.update(character);

        return hash.digest();
    }
};

namespace
{
    enum class Precedence : uint8_t
    {
        None,
        Assignment,  // =
        Conditional, // ?
        Or,          // or
        And,         // and
        Equality,    // == !=
        Comparison,  // < > <= >=
        Term,        // + -
        Factor,      // * /
        Unary,       // ! -
        Call,        // . ()
        Primary,

        Max // Only for array type operations
    };

    struct ParseRule
    {
        std::function<void()> prefix;
        std::function<void()> infix;
        Precedence precedence;
    };

    struct Local
    {
        std::string_view name;
        int depth;
        bool isCaptured;
    };

    struct Loop
    {
        Loop(size_t setStart, int setDepth, Loop* setEnclosing) : start{setStart}, depth{setDepth}, exitJumps{}, enclosing{setEnclosing} {}

        size_t start;
        int depth;
        std::vector<size_t> exitJumps;

        Loop* enclosing;
    };

    struct Class
    {
        Class(Class* setEnclosing) : enclosing{setEnclosing} {}

        Class* enclosing{nullptr};
        bool hasSuperclass = false;
    };

    struct Upvalue
    {
        uint8_t index;
        bool isLocal;
    };

    enum class FunctionType : uint8_t
    {
        Script,
        Function,
        Method,
        Initalizer
    };

    struct Function
    {
        Function(FunctionType setType, Chunk* setChunk, Function* setEnclosing = nullptr) : type{setType}, chunk{setChunk}, enclosing{setEnclosing}
        {
            Local& reservedLocal = locals[localCount++];

            reservedLocal.depth = 0;

            if(type == FunctionType::Method || type == FunctionType::Initalizer)
                reservedLocal.name = "this";
            else
                reservedLocal.name = "";

            reservedLocal.isCaptured = false;
        }

        FunctionType type;

        Chunk* chunk;
        unordered_map<Value, size_t> constantsMap;
        unordered_map<std::string_view, size_t> stringConstantsMap;

        static constexpr const size_t MAXIMUM_LOCAL_VARIABLES = 256;
        Local locals[MAXIMUM_LOCAL_VARIABLES];
        int localCount = 0;
        int scopeDepth = 0;

        static constexpr const size_t MAXIMUM_UPVALUES = 256;
        Upvalue upvalues[MAXIMUM_UPVALUES];
        size_t upvalueCount = 0;

        Function* enclosing;
    };

    class Parser
    {
        public:
        Parser(Scanner&& setScanner, Chunk& setChunk) : scanner{std::move(setScanner)}, script{FunctionType::Script, &setChunk}, function{&script}
        {
            rules[static_cast<size_t>(TokenType::LeftBracket)]  = ParseRule{std::bind_front(&Parser::grouping, this), std::bind_front(&Parser::call, this),   Precedence::Call};
            rules[static_cast<size_t>(TokenType::RightBracket)] = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::LeftBrace)]    = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::RightBrace)]   = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Comma)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Dot)]          = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::dot, this),    Precedence::Call};
            rules[static_cast<size_t>(TokenType::Minus)]        = ParseRule{std::bind_front(&Parser::unary, this),    std::bind_front(&Parser::binary, this), Precedence::Term};
            rules[static_cast<size_t>(TokenType::Plus)]         = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Term};
            rules[static_cast<size_t>(TokenType::Semicolon)]    = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Slash)]        = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Factor};
            rules[static_cast<size_t>(TokenType::Star)]         = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Factor};
            rules[static_cast<size_t>(TokenType::Colon)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::QuestionMark)] = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::ternary, this),Precedence::Conditional};
            rules[static_cast<size_t>(TokenType::Bang)]         = ParseRule{std::bind_front(&Parser::unary, this),    std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::BangEqual)]    = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Equality};
            rules[static_cast<size_t>(TokenType::Equal)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::EqualEqual)]   = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Equality};
            rules[static_cast<size_t>(TokenType::Greater)]      = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Comparison};
            rules[static_cast<size_t>(TokenType::GreaterEqual)] = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Comparison};
            rules[static_cast<size_t>(TokenType::Less)]         = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Comparison};
            rules[static_cast<size_t>(TokenType::LessEqual)]    = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::binary, this), Precedence::Comparison};
            rules[static_cast<size_t>(TokenType::Identifier)]   = ParseRule{std::bind_front(&Parser::variable, this), std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::String)]       = ParseRule{std::bind_front(&Parser::string, this),   std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Number)]       = ParseRule{std::bind_front(&Parser::number, this),   std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::And)]          = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::and_, this),   Precedence::And};
            rules[static_cast<size_t>(TokenType::Class)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Else)]         = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::False)]        = ParseRule{std::bind_front(&Parser::literal, this),  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::For)]          = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Fun)]          = ParseRule{std::bind_front(&Parser::lambda, this),   std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::If)]           = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Null)]         = ParseRule{std::bind_front(&Parser::literal, this),  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Or)]           = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::or_, this),    Precedence::Or};
            rules[static_cast<size_t>(TokenType::Print)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Return)]       = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Super)]        = ParseRule{std::bind_front(&Parser::super_, this),   std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::This)]         = ParseRule{std::bind_front(&Parser::this_, this),    std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::True)]         = ParseRule{std::bind_front(&Parser::literal, this),  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Let)]          = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::While)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Break)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Continue)]     = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Switch)]       = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Case)]         = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Default)]      = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::EndOfFile)]    = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
        }

        Parser(const Parser& copyFrom) = delete;
        Parser& operator=(const Parser& copyFrom) = delete;

        Parser(Parser&& moveFrom) = default;
        Parser& operator=(Parser&& moveFrom) = default;

        ~Parser() = default;

        void errorAt(std::string_view message, uint32_t line)
        {
            std::println(std::cerr, "Error {} on line {}", message, line);
            panicMode = true;
        }

        void advance()
        {
            previous = current;

            while(true)
            {
                std::expected<Token, ScannerError> possibleToken = scanner.nextToken();

                if(possibleToken.has_value())
                {
                    current = std::move(*possibleToken);
                    break;
                }

                errorAt(possibleToken.error().message, possibleToken.error().line);
            }
        }

        void expect(TokenType type, std::string_view message)
        {
            if(current.type == type)
            {
                advance();
                return;
            }

            errorAt(message, current.line);
        }

        bool match(TokenType type)
        {
            if(current.type != type)
                return false;

            advance();
            return true;
        }

        void emitByte(uint8_t byte)
        {
            function->chunk->writeCode(byte, previous.line);
        }

        void emitByte(Opcode byte)
        {
            emitByte(static_cast<uint8_t>(byte));
        }

        size_t emitJump(Opcode jumpInstruction)
        {
            emitByte(jumpInstruction); // TODO add longer jump support
            emitByte(0xFF);
            emitByte(0xFF);

            return function->chunk->getCode().size() - 2;
        }

        void emitLoop(size_t loopStart)
        {
            emitByte(Opcode::LOOP);

            size_t offset = function->chunk->getCode().size() - loopStart + 2;

            if(offset > std::numeric_limits<uint16_t>::max())
                errorAt("Loop body is to large to encode", previous.line);

            uint16_t encodedOffset = native_to_little(static_cast<uint16_t>(offset));

            emitByte(encodedOffset & 0xFF);
            emitByte((encodedOffset >> 8) & 0xFF);
        }

        void patchJump(size_t offset)
        {
            size_t jump = function->chunk->getCode().size() - offset - 2;

            if(jump > std::numeric_limits<uint16_t>::max())
                errorAt("Jump to big to encode", previous.line);

            uint16_t encodedJump = native_to_little(static_cast<uint16_t>(jump));

            function->chunk->getCode()[offset] = encodedJump & 0xFF;
            function->chunk->getCode()[offset + 1] = (encodedJump >> 8) & 0xFF;
        }

        ParseRule* getRule(TokenType type)
        {
            debug_assert(static_cast<size_t>(type) < static_cast<size_t>(TokenType::Max), std::format("Invalid token type of '{}' passed", static_cast<int>(type)));

            return &rules[static_cast<size_t>(type)];
        }

        bool isAssignment()
        {
            return match(TokenType::Equal) || match(TokenType::PlusEqual) || match(TokenType::MinusEqual) || match(TokenType::SlashEqual) || match(TokenType::StarEqual);
        }

        void parsePrecedence(Precedence precedence)
        {
            advance();
            std::function<void()> prefixRule = getRule(previous.type)->prefix;
            if(!prefixRule)
            {
                errorAt("Expected expression", previous.line);
                return;
            }

            canAssign = precedence <= Precedence::Assignment;
            prefixRule();

            while(precedence <= getRule(current.type)->precedence)
            {
                advance();
                std::function<void()> infixRule = getRule(previous.type)->infix;

                debug_assert(infixRule, "Expected getRule to return valid infix function");

                infixRule();
            }

            if(canAssign && isAssignment())
                errorAt("Invalid assignment target", previous.line);
        }

        void writeConstant(Value&& value, uint32_t line)
        {
            if(function->constantsMap.contains(value))
            {
                function->chunk->writeConstantIndex(function->constantsMap[value], line);
                return;
            }

            function->constantsMap.insert(value, function->chunk->writeConstant(value, line));
        }

        size_t addConstant(Value&& value)
        {
            if(function->constantsMap.contains(value))
                return function->constantsMap[value];

            size_t newIndex = function->chunk->addConstant(value);
            function->constantsMap.insert(value, newIndex);
            return newIndex;
        }

        size_t addStringConstant(std::string_view name)
        {
            if(function->stringConstantsMap.contains(name))
                return function->stringConstantsMap[name];

            size_t newIndex = function->chunk->addConstant(Value{reinterpret_cast<Object*>(new ObjectString{name})});
            function->stringConstantsMap.insert(name, newIndex);
            return newIndex;
        }

        int resolveLocal(std::string_view name, Function* resolveFunction)
        {
            for(int localIndex = resolveFunction->localCount - 1; localIndex >= 0; localIndex--)
            {
                if(name == resolveFunction->locals[localIndex].name)
                    return localIndex;
            }

            return -1;
        }

        int addUpvalue(Function* addingFunction, uint8_t index, bool isLocal)
        {
            for(size_t upvalueIndex = 0; upvalueIndex < addingFunction->upvalueCount; upvalueIndex++)
            {
                Upvalue& upvalue = addingFunction->upvalues[upvalueIndex];
                if(upvalue.index == index && upvalue.isLocal == isLocal)
                    return upvalueIndex;
            }

            if(addingFunction->upvalueCount == Function::MAXIMUM_UPVALUES)
            {
                errorAt("Too many closure variables in function", previous.line);
                return 0;
            }

            addingFunction->upvalues[addingFunction->upvalueCount].isLocal = isLocal;
            addingFunction->upvalues[addingFunction->upvalueCount].index = index;
            return addingFunction->upvalueCount++;
        }

        int resolveUpvalue(Function* resolveFunction, std::string_view name)
        {
            if(!resolveFunction->enclosing)
                return -1;

            int local = resolveLocal(name, resolveFunction->enclosing);
            if(local != -1)
            {
                resolveFunction->enclosing->locals[local].isCaptured = true;
                return addUpvalue(resolveFunction, static_cast<uint8_t>(local), true);
            }

            int upvalue = resolveUpvalue(resolveFunction->enclosing, name);
            if(upvalue != -1)
                return addUpvalue(resolveFunction, static_cast<uint8_t>(upvalue), false);

            return -1;
        }

        void dot()
        {
            expect(TokenType::Identifier, "expect property name after '.'");
            uint8_t name = addStringConstant(previous.string);

            if(canAssign && isAssignment())
            {
                if(previous.type != TokenType::Equal)
                    emitByte(Opcode::DUPLICATE);

                compileAssignment(Opcode::GET_PROPERTY, Opcode::SET_PROPERTY, name);
                emitByte(name);
            }
            else if(match(TokenType::LeftBracket))
            {
                uint8_t argumentCount = argumentList();
                emitByte(Opcode::INVOKE);
                emitByte(name);
                emitByte(argumentCount);
            }
            else
            {
                emitByte(Opcode::GET_PROPERTY);
                emitByte(name);
            }
        }

        void and_()
        {
            size_t endJump = emitJump(Opcode::JUMP_IF_FALSE);

            emitByte(Opcode::POP);
            parsePrecedence(Precedence::And);

            patchJump(endJump);
        }

        void or_()
        {
            size_t elseJump = emitJump(Opcode::JUMP_IF_FALSE); // TODO add JUMP_IF_TRUE
            size_t endJump = emitJump(Opcode::JUMP);

            patchJump(elseJump);
            emitByte(Opcode::POP);

            parsePrecedence(Precedence::Or);
            patchJump(endJump);
        }

        void ternary()
        {
            size_t elseJump = emitJump(Opcode::JUMP_IF_FALSE);
            emitByte(Opcode::POP);

            parsePrecedence(Precedence::Conditional);

            size_t endJump = emitJump(Opcode::JUMP);

            patchJump(elseJump);
            emitByte(Opcode::POP);

            expect(TokenType::Colon, "Expect ':' for ternary operator");

            parsePrecedence(Precedence::Assignment);

            patchJump(endJump);
        }

        void compileAssignment(Opcode getOpcode, Opcode setOpcode, size_t variableIndex)
        {
            const TokenType assignmentType = previous.type;

            switch(assignmentType)
            {
                case TokenType::Equal:
                    break;

                case TokenType::PlusEqual:
                case TokenType::MinusEqual:
                case TokenType::SlashEqual:
                case TokenType::StarEqual:
                    emitByte(getOpcode);
                    emitByte(variableIndex);
                    break;

                default: debug_assert(true, std::format("Token '{}' shouldn't be passed to assignment", tokenTypeToString(previous.type)));
            }

            expression();

            switch(assignmentType)
            {
                case TokenType::Equal:
                    break;

                case TokenType::PlusEqual:
                    emitByte(Opcode::ADD);
                    break;

                case TokenType::MinusEqual:
                    emitByte(Opcode::SUBTRACT);
                    break;

                case TokenType::SlashEqual:
                    emitByte(Opcode::DIVIDE);
                    break;

                case TokenType::StarEqual:
                    emitByte(Opcode::MULTIPLY);
                    break;

                default: break; //unreachable
            }

            emitByte(setOpcode);
        }

        uint8_t argumentList()
        {
            uint8_t argumentCount = 0;
            if(current.type != TokenType::RightBracket)
            {
                do {
                    expression();

                    if(argumentCount == 255)
                    {
                        errorAt("Can't have more than 255 arguments", previous.line);
                        break;
                    }

                    argumentCount++;
                } while(match(TokenType::Comma));
            }

            expect(TokenType::RightBracket, "Expect ')' after arguments");

            return argumentCount;
        }

        void call()
        {
            uint8_t argumentCount = argumentList();
            emitByte(Opcode::CALL);
            emitByte(argumentCount);
        }

        void makeFunction(std::string_view name, FunctionType type)
        {
            ObjectFunction* newFunction = new ObjectFunction{new ObjectString{name}};

            Function currentFunction{type, &newFunction->getChunk(), function};
            function = &currentFunction;

            functionCount++;
            if(functionCount == MAXIMUM_FUNCTION_DEPTH)
            {
                errorAt("Maximum function depth exceeded", previous.line);
                return;
            }

            beginScope();

            expect(TokenType::LeftBracket, "Expect '(' after function name");

            if(current.type != TokenType::RightBracket)
            {
                do {
                    if(newFunction->getArity() == 255)
                    {
                        errorAt("Can't have more then 255 parameters.", previous.line);
                        return;
                    }
                    newFunction->setArity()++;

                    uint8_t constant = parseVariable("Expect parameter name.");
                    defineVariable(constant, previous.string);
                } while(match(TokenType::Comma));
            }

            expect(TokenType::RightBracket, "Expect ')' after parameters");
            expect(TokenType::LeftBrace, "Expect '{' before function body");

            blockStatement();

            if(function->type != FunctionType::Initalizer)
                emitByte(Opcode::CONSTANT_NULL);
            else
            {
                emitByte(Opcode::GET_LOCAL);
                emitByte(0);
            }

            emitByte(Opcode::RETURN);

            endScope();

            function = function->enclosing;
            functionCount--;

            emitByte(Opcode::CLOSURE);
            emitByte(static_cast<uint8_t>(addConstant(Value{reinterpret_cast<Object*>(newFunction)}))); // TODO add size checking

            newFunction->setUpvalueCount(currentFunction.upvalueCount);

            for(size_t upvalueIndex = 0; upvalueIndex < currentFunction.upvalueCount; upvalueIndex++)
            {
                emitByte(currentFunction.upvalues[upvalueIndex].isLocal ? 1 : 0);
                emitByte(currentFunction.upvalues[upvalueIndex].index);
            }
        }

        void lambda()
        {
            makeFunction("", FunctionType::Function);
        }

        void handleVariable(std::string_view name, bool allowAssignment)
        {
            Opcode getOpcode, setOpcode;
            int variableIndex = resolveLocal(name, function);

            if(variableIndex != -1)
            {
                getOpcode = Opcode::GET_LOCAL;
                setOpcode = Opcode::SET_LOCAL;
            }
            else if((variableIndex = resolveUpvalue(function, name)) != -1)
            {
                getOpcode = Opcode::GET_UPVALUE;
                setOpcode = Opcode::SET_UPVALUE;
            }
            else
            {
                variableIndex = addStringConstant(name);
                getOpcode = Opcode::GET_GLOBAL;
                setOpcode = Opcode::SET_GLOBAL;
            }

            if(allowAssignment && isAssignment())
                compileAssignment(getOpcode, setOpcode, variableIndex);
            else
                emitByte(getOpcode);

            emitByte(variableIndex);
        }

        void variable()
        {
            handleVariable(previous.string, canAssign);
        }

        void this_()
        {
            if(!currentClass)
            {
                errorAt("Can't use 'this' outside of a class", previous.line);
                return;
            }

            handleVariable(previous.string, false);
        }

        void super_()
        {
            if(!currentClass)
            {
                errorAt("Can't use 'super' outside of a class", previous.line);
                return;
            }
            else if(!currentClass->hasSuperclass)
            {
                errorAt("Can't use 'super' in a class without a superclass", previous.line);
                return;
            }

            expect(TokenType::Dot, "Expect '.' after 'super'");
            expect(TokenType::Identifier, "Expect superclass method name.");

            uint8_t name = addStringConstant(previous.string);

            handleVariable("this", false);

            if(match(TokenType::LeftBracket))
            {
                uint8_t argumentCount = argumentList();

                handleVariable("super", false);
                emitByte(Opcode::SUPER_INVOKE);
                emitByte(name);
                emitByte(argumentCount);
            }
            else
            {
                handleVariable("super", false);

                emitByte(Opcode::GET_SUPER);
                emitByte(name);
            }
        }

        void string()
        {
            writeConstant(Value{reinterpret_cast<Object*>(new ObjectString{previous.string.substr(1, previous.string.size() - 2)})}, previous.line);
        }

        void number()
        {
            NumberType value;
            std::from_chars(previous.string.data(), previous.string.data() + previous.string.size(), value);

            if(function->chunk->getConstants().size() > 16777215)
            {
                errorAt("To many constants", previous.line);
                return;
            }

            writeConstant(Value{value}, previous.line);
        }

        void literal()
        {
            switch(previous.type)
            {
                case TokenType::Null:  emitByte(Opcode::CONSTANT_NULL); break;
                case TokenType::True:  emitByte(Opcode::CONSTANT_TRUE); break;
                case TokenType::False: emitByte(Opcode::CONSTANT_FALSE); break;
                default: debug_assert(true, std::format("Token '{}' shouldn't be able to be passed to literal", tokenTypeToString(previous.type))); return;
            }
        }

        void grouping()
        {
            expression();
            expect(TokenType::RightBracket, "Expect closing ')'");
        }

        void unary()
        {
            TokenType operation = previous.type;
            parsePrecedence(Precedence::Unary);

            switch(operation)
            {
                case TokenType::Minus: emitByte(Opcode::NEGATE); break;
                case TokenType::Bang:  emitByte(Opcode::NOT); break;
                default: debug_assert(true, std::format("Operator '{}' shouldn't be able to be passed to unary", tokenTypeToString(operation))); return;
            }
        }

        void binary()
        {
            TokenType operation = previous.type;
            ParseRule* rule = getRule(operation);

            debug_assert(static_cast<uint8_t>(rule->precedence) + 1 < static_cast<uint8_t>(Precedence::Max), "Rule precedence + 1 should be valid precedence");

            parsePrecedence(static_cast<Precedence>(static_cast<uint8_t>(rule->precedence) + 1));

            switch(operation)
            {
                case TokenType::EqualEqual:   emitByte(Opcode::EQUAL); break;
                case TokenType::BangEqual:    emitByte(Opcode::NOT_EQUAL); break;
                case TokenType::Greater:      emitByte(Opcode::GREATER); break;
                case TokenType::GreaterEqual: emitByte(Opcode::GREATER_EQUAL); break;
                case TokenType::Less:         emitByte(Opcode::LESS); break;
                case TokenType::LessEqual:    emitByte(Opcode::LESS_EQUAL); break;
                case TokenType::Plus:         emitByte(Opcode::ADD); break;
                case TokenType::Minus:        emitByte(Opcode::SUBTRACT); break;
                case TokenType::Star:         emitByte(Opcode::MULTIPLY); break;
                case TokenType::Slash:        emitByte(Opcode::DIVIDE); break;
                default: debug_assert(true, std::format("Operator '{}' shouldn't be able to be passed to binary", tokenTypeToString(operation))); return;
            }
        }

        void expression()
        {
            parsePrecedence(Precedence::Assignment);
        }

        void printStatement()
        {
            expression();
            expect(TokenType::Semicolon, "Expect ';' after print statement.");
            emitByte(Opcode::PRINT);
        }

        void ifStatement()
        {
            expect(TokenType::LeftBracket, "Expect '(' after 'if'");
            expression();
            expect(TokenType::RightBracket, "Expect closing ')' after condition");

            Vector<size_t> elseJumps;

            size_t thenJump = emitJump(Opcode::JUMP_IF_FALSE);
            emitByte(Opcode::POP);
            statement();

            elseJumps.push_back(emitJump(Opcode::JUMP));

            while(match(TokenType::Else) && match(TokenType::If))
            {
                patchJump(thenJump);
                emitByte(Opcode::POP);

                expect(TokenType::LeftBracket, "Expect '(' after 'else if'");
                expression();
                expect(TokenType::RightBracket, "Expect closing ')' after condition");

                thenJump = emitJump(Opcode::JUMP_IF_FALSE);
                emitByte(Opcode::POP);
                statement();

                elseJumps.push_back(emitJump(Opcode::JUMP));
            }

            patchJump(thenJump);
            emitByte(Opcode::POP);

            if(previous.type == TokenType::Else)
                statement();

            for(size_t elseJump : elseJumps)
                patchJump(elseJump);
        }

        void switchStatement()
        {
            expect(TokenType::LeftBracket, "Expect '(' after switch");
            expression();
            expect(TokenType::RightBracket, "Expect closing ')' after condition");

            expect(TokenType::LeftBrace, "Expect '{' after switch condition");

            Vector<size_t> elseJumps;
            int thenJump = -1;

            while(match(TokenType::Case))
            {
                if(thenJump != -1)
                {
                    patchJump(thenJump);
                    emitByte(Opcode::POP);
                }

                emitByte(Opcode::GET_LOCAL);
                emitByte(function->localCount);

                expression();
                expect(TokenType::Colon, "Expect ':' after case");

                emitByte(Opcode::EQUAL);

                thenJump = emitJump(Opcode::JUMP_IF_FALSE);
                emitByte(Opcode::POP);
                emitByte(Opcode::POP);

                while(current.type != TokenType::Case && current.type != TokenType::Default && current.type != TokenType::RightBrace && current.type != TokenType::EndOfFile)
                    statement();

                elseJumps.push_back(emitJump(Opcode::JUMP));
            }

            if(thenJump != -1)
            {
                patchJump(thenJump);
                emitByte(Opcode::POP);
            }

            emitByte(Opcode::POP);

            if(match(TokenType::Default))
            {
                expect(TokenType::Colon, "Expect ':' after default");

                while(current.type != TokenType::RightBrace && current.type != TokenType::EndOfFile)
                    statement();
            }

            expect(TokenType::RightBrace, "Expect '}' after switch cases");

            for(size_t elseJump : elseJumps)
                patchJump(elseJump);
        }


        Loop startLoop()
        {
            Loop newLoop{function->chunk->getCode().size(), function->scopeDepth, currentLoop};

            currentLoop = &newLoop;

            return newLoop;
        }

        void endLoop(Loop& endingLoop)
        {
            for(size_t exitJump : endingLoop.exitJumps)
                patchJump(exitJump);

            currentLoop = endingLoop.enclosing;
        }

        void whileStatement()
        {
            Loop loop = startLoop();

            expect(TokenType::LeftBracket, "Expect '(' after 'while'");
            expression();
            expect(TokenType::RightBracket, "Expect closing ')' after condition");

            size_t exitJump = emitJump(Opcode::JUMP_IF_FALSE);

            emitByte(Opcode::POP);
            statement();

            emitLoop(loop.start);

            patchJump(exitJump);
            emitByte(Opcode::POP);

            endLoop(loop);
        }

        void forStatement()
        {
            beginScope();

            expect(TokenType::LeftBracket, "Expect '(' after 'for'");

            std::string_view loopVariableName;
            int loopVariableIndex = -1;

            if(match(TokenType::Semicolon));
            else if(match(TokenType::Let))
            {
                loopVariableName = current.string;
                variableDeclaration();
                loopVariableIndex = function->localCount - 1;
            }
            else
                expressionStatement();

            Loop loop = startLoop();

            int exitJump = -1;
            if(!match(TokenType::Semicolon))
            {
                expression();
                expect(TokenType::Semicolon, "Expect ';' after condition in for loop");

                exitJump = emitJump(Opcode::JUMP_IF_FALSE);
                emitByte(Opcode::POP);
            }

            if(!match(TokenType::RightBracket))
            {
                size_t bodyJump = emitJump(Opcode::JUMP);
                size_t incrementStart = function->chunk->getCode().size();

                expression();
                emitByte(Opcode::POP);

                expect(TokenType::RightBracket, "Expect closing ')' for 'for' statement");

                emitLoop(loop.start);
                loop.start = incrementStart;
                patchJump(bodyJump);
            }

            // Creates a temporary local so the closure can capture the incrementing variable as expected by users
            int innerVariable = -1;
            if(loopVariableIndex != -1)
            {
                beginScope();
                emitByte(Opcode::GET_LOCAL);
                emitByte(static_cast<uint8_t>(loopVariableIndex));
                addLocal(loopVariableName);
                innerVariable = function->localCount - 1;
            }

            statement();

            // Put it back to work properly with conditional
            if(loopVariableIndex != -1)
            {
                emitByte(Opcode::GET_LOCAL);
                emitByte(static_cast<uint8_t>(innerVariable));
                emitByte(Opcode::SET_LOCAL);
                emitByte(static_cast<uint8_t>(loopVariableIndex));
                emitByte(Opcode::POP);

                endScope();
            }

            emitLoop(loop.start);

            if(exitJump != -1)
            {
                patchJump(exitJump);
                emitByte(Opcode::POP);
            }

            endLoop(loop);
            endScope();
        }

        void popLocals(int depth)
        {
            for(int i = function->localCount - 1; i >= 0 && function->locals[i].depth > depth; i--)
            {
                if(function->locals[function->localCount - 1].isCaptured)
                    emitByte(Opcode::CLOSE_UPVALUE);
                else
                    emitByte(Opcode::POP);
            }
        }

        void continueStatement()
        {
            if(!currentLoop)
            {
                errorAt("continue must be in a loop", previous.line);
                return;
            }

            popLocals(currentLoop->depth);

            emitLoop(currentLoop->start);

            expect(TokenType::Semicolon, "Expect ';' after continue");
        }

        void breakStatement()
        {
            if(!currentLoop)
            {
                errorAt("break must be in a loop", previous.line);
                return;
            }

            popLocals(currentLoop->depth);

            currentLoop->exitJumps.push_back(emitJump(Opcode::JUMP));

            expect(TokenType::Semicolon, "Expect ';' after break");
        }

        void returnStatement()
        {
            if(function->type == FunctionType::Script)
            {
                errorAt("return must be inside a function", previous.line);
                return;
            }

            if(match(TokenType::Semicolon))
            {
                if(function->type != FunctionType::Initalizer)
                    emitByte(Opcode::CONSTANT_NULL);
                else
                {
                    emitByte(Opcode::GET_LOCAL);
                    emitByte(0);
                }

                emitByte(Opcode::RETURN);
            }
            else
            {
                if(function->type == FunctionType::Initalizer)
                {
                    errorAt("Can't return values from an initalizer", previous.line);
                    return;
                }
                expression();
                expect(TokenType::Semicolon, "Expect ';' after return value");
                emitByte(Opcode::RETURN);
            }
        }

        void blockStatement()
        {
            while(current.type != TokenType::RightBrace && current.type != TokenType::EndOfFile)
                declaration();

            expect(TokenType::RightBrace, "Expect '}' after block");
        }

        void beginScope()
        {
            function->scopeDepth++;
        }

        void endScope()
        {
            function->scopeDepth--;

            while(function->localCount > 0 && function->locals[function->localCount - 1].depth > function->scopeDepth)
            {
                if(function->locals[function->localCount - 1].isCaptured)
                    emitByte(Opcode::CLOSE_UPVALUE);
                else
                    emitByte(Opcode::POP); // TODO Special instruction for batch removal

                function->localCount--;
            }
        }

        void expressionStatement()
        {
            expression();
            expect(TokenType::Semicolon, "Expect ';' after expression statement.");
            emitByte(Opcode::POP);
        }

        void statement()
        {
            if(match(TokenType::Print))
                printStatement();
            else if(match(TokenType::If))
                ifStatement();
            else if(match(TokenType::Switch))
                switchStatement();
            else if(match(TokenType::While))
                whileStatement();
            else if(match(TokenType::For))
                forStatement();
            else if(match(TokenType::Continue))
                continueStatement();
            else if(match(TokenType::Break))
                breakStatement();
            else if(match(TokenType::Return))
                returnStatement();
            else if(match(TokenType::LeftBrace))
            {
                beginScope();
                blockStatement();
                endScope();
            }
            else
                expressionStatement();
        }

        size_t parseVariable(std::string_view errorMessage)
        {
            expect(TokenType::Identifier, errorMessage);

            if(function->scopeDepth > 0)
                return 0;

            debug_assert(function->chunk->getConstants().size() < 256, "Too many constants for global variable to work");

            return addStringConstant(previous.string);
        }

        void addLocal(std::string_view name)
        {
            if(function->localCount == Function::MAXIMUM_LOCAL_VARIABLES)
            {
                errorAt("Too many local variables in block", previous.line);
                return;
            }

            Local& local = function->locals[function->localCount++];
            local.name = name;
            local.depth = function->scopeDepth;
            local.isCaptured = false;
        }

        void defineVariable(size_t globalIndex, std::string_view name)
        {
            if(function->scopeDepth == 0)
            {
                emitByte(Opcode::DEFINE_GLOBAL);
                emitByte(static_cast<uint8_t>(globalIndex));
            }
            else
                addLocal(name);
        }

        void variableDeclaration()
        {
            size_t globalIndex = parseVariable("Expect variable name");

            std::string_view name = previous.string;

            if(match(TokenType::Equal))
                expression();
            else
                emitByte(Opcode::CONSTANT_NULL);

            expect(TokenType::Semicolon, "Expected ';' after variable declaration");

            for(int localIndex = function->localCount - 1; localIndex >= 0; localIndex--)
            {
                Local& local = function->locals[localIndex];
                if(local.depth != -1 && local.depth < function->scopeDepth)
                    break;

                if(name == local.name)
                    errorAt("Already a variable in scope by the same name", previous.line);
            }

            defineVariable(globalIndex, name);
        }

        void synchronize()
        {
            compileError = true;
            panicMode = false;

            while(current.type != TokenType::EndOfFile)
            {
                if(previous.type == TokenType::Semicolon)
                    return;

                switch(current.type)
                {
                    case TokenType::Class:
                    case TokenType::Fun:
                    case TokenType::Let:
                    case TokenType::For:
                    case TokenType::If:
                    case TokenType::While:
                    case TokenType::Print:
                    case TokenType::Return:
                        return;

                    default:
                        break;
                }

                advance();
            }
        }

        void functionDeclaration()
        {
            uint8_t globalIndex = parseVariable("Expected function name");
            std::string_view name = previous.string;

            makeFunction(name, FunctionType::Function);

            defineVariable(globalIndex, name);
        }

        void method()
        {
            expect(TokenType::Fun, "Expected 'fun' to declare method");
            expect(TokenType::Identifier, "Expected method name");

            std::string_view methodName = previous.string;

            uint8_t nameConstant = addStringConstant(methodName);

            makeFunction(methodName, (methodName == "init") ? FunctionType::Initalizer : FunctionType::Method);

            emitByte(Opcode::METHOD);
            emitByte(nameConstant);
        }

        void classDeclaration()
        {
            expect(TokenType::Identifier, "Expect class name");

            std::string_view className = previous.string;
            uint8_t nameConstant = addStringConstant(className);

            emitByte(Opcode::CLASS);
            emitByte(nameConstant);
            defineVariable(nameConstant, className);

            Class theClass{currentClass};
            currentClass = &theClass;

            if(match(TokenType::Colon))
            {
                expect(TokenType::Identifier, "Expect super class name");
                handleVariable(previous.string, false);

                if(className == previous.string)
                {
                    errorAt("A class can't inherit from itself", previous.line);
                    return;
                }

                beginScope();
                addLocal("super");

                handleVariable(className, false);
                emitByte(Opcode::INHERIT);

                theClass.hasSuperclass = true;
            }

            handleVariable(className, false);
            expect(TokenType::LeftBrace, "Expect '{' before class body");

            while(current.type != TokenType::RightBrace && current.type != TokenType::EndOfFile)
                method();

            expect(TokenType::RightBrace, "Expect '}' after class body");
            emitByte(Opcode::POP);

            if(theClass.hasSuperclass)
                endScope();

            currentClass = currentClass->enclosing;
        }

        void declaration()
        {
            if(match(TokenType::Fun))
                functionDeclaration();
            else if(match(TokenType::Class))
                classDeclaration();
            else if(match(TokenType::Let))
                variableDeclaration();
            else
                statement();

            if(panicMode)
                synchronize();
        }

        void compile()
        {
            advance();

            while(!match(TokenType::EndOfFile))
                declaration();

            emitByte(Opcode::CONSTANT_NULL);
            emitByte(Opcode::RETURN);
            expect(TokenType::EndOfFile, "Expect end of expression");
        }

        private:
        Scanner scanner;
        Token current;
        Token previous;

        ParseRule rules[static_cast<size_t>(TokenType::Max)];

        Loop* currentLoop{nullptr};
        Class* currentClass{nullptr};

        bool canAssign = false;

        bool panicMode = false;
        bool compileError = false;

        static constexpr const size_t MAXIMUM_FUNCTION_DEPTH = 256;
        Function script;
        Function* function{nullptr};
        size_t functionCount = 0;
    };
}

Chunk compile(Scanner&& scanner)
{
    Chunk chunk;

    Parser parser{std::move(scanner), chunk};
    parser.compile();

    return chunk;
}
