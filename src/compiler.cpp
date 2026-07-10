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
    };

    struct Loop
    {
        Loop(size_t setStart, int setDepth, Loop* setEnclosing) : start{setStart}, depth{setDepth}, exitJumps{}, enclosing{setEnclosing} {}

        size_t start;
        int depth;
        std::vector<size_t> exitJumps;

        Loop* enclosing;
    };

    struct Function
    {
        Function(Chunk* setChunk, Function* setEnclosing = nullptr) : chunk{setChunk}, enclosing{setEnclosing} {}

        Chunk* chunk;
        unordered_map<Value, size_t> constantsMap;

        Function* enclosing;
    };

    class Parser
    {
        public:
        Parser(Scanner&& setScanner, Chunk& setChunk) : scanner{std::move(setScanner)}, script{&setChunk}, function{&script}
        {
            rules[static_cast<size_t>(TokenType::LeftBracket)]  = ParseRule{std::bind_front(&Parser::grouping, this), std::bind_front(&Parser::call, this),   Precedence::Call};
            rules[static_cast<size_t>(TokenType::RightBracket)] = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::LeftBrace)]    = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::RightBrace)]   = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Comma)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Dot)]          = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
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
            rules[static_cast<size_t>(TokenType::Fun)]          = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::If)]           = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Null)]         = ParseRule{std::bind_front(&Parser::literal, this),  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Or)]           = ParseRule{std::function<void()>{},                  std::bind_front(&Parser::or_, this),    Precedence::Or};
            rules[static_cast<size_t>(TokenType::Print)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Return)]       = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Super)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::This)]         = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::True)]         = ParseRule{std::bind_front(&Parser::literal, this),  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Let)]          = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::While)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Break)]        = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Continue)]     = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Switch)]       = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Case)]         = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::Default)]      = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};
            rules[static_cast<size_t>(TokenType::EndOfFile)]    = ParseRule{std::function<void()>{},                  std::function<void()>{},                Precedence::None};

            Local& reservedLocal = locals[localCount++];
            reservedLocal.depth = 0;
            reservedLocal.name = "";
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

        ObjectString* internString(std::string_view string)
        {
            if(!stringsMap.contains(string))
                return new ObjectString{string};

            return stringsMap[string];
        }

        int resolveLocal(std::string_view name)
        {
            for(int localIndex = localCount - 1; localIndex >= 0; localIndex--)
            {
                if(name == locals[localIndex].name)
                    return localIndex;
            }

            return -1;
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

        void variable()
        {
            Opcode getOpcode, setOpcode;
            int variableIndex = resolveLocal(previous.string);

            if(variableIndex != -1)
            {
                getOpcode = Opcode::GET_LOCAL;
                setOpcode = Opcode::SET_LOCAL;
            }
            else
            {
                variableIndex = addConstant(Value{reinterpret_cast<Object*>(internString(previous.string))});
                getOpcode = Opcode::GET_GLOBAL;
                setOpcode = Opcode::SET_GLOBAL;
            }

            if(canAssign && isAssignment())
                compileAssignment(getOpcode, setOpcode, variableIndex);
            else
                emitByte(getOpcode);

            emitByte(variableIndex);
        }

        void string()
        {
            writeConstant(Value{reinterpret_cast<Object*>(internString(previous.string.substr(1, previous.string.size() - 2)))}, previous.line);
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
                emitByte(localCount);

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
            Loop newLoop{function->chunk->getCode().size(), scopeDepth, currentLoop};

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

            if(match(TokenType::Semicolon));
            else if(match(TokenType::Let))
                variableDeclaration();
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

            statement();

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
            for(int i = localCount - 1; i >= 0 && locals[i].depth > depth; i--)
                emitByte(Opcode::POP);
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
            if(function == &script)
            {
                errorAt("return must be inside a function", previous.line);
                return;
            }

            if(match(TokenType::Semicolon))
            {
                emitByte(Opcode::CONSTANT_NULL);
                emitByte(Opcode::RETURN);
            }
            else
            {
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
            scopeDepth++;
        }

        void endScope()
        {
            scopeDepth--;

            while(localCount > 0 && locals[localCount - 1].depth > scopeDepth)
            {
                emitByte(Opcode::POP); // TODO Special instruction for batch removal
                localCount--;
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

            if(scopeDepth > 0)
                return 0;

            debug_assert(function->chunk->getConstants().size() < 256, "Too many constants for global variable to work");

            return addConstant(Value{reinterpret_cast<Object*>(internString(previous.string))});
        }

        void addLocal(std::string_view name)
        {
            if(localCount == MAXIMUM_LOCAL_VARIABLES)
            {
                errorAt("Too many local variables in block", previous.line);
                return;
            }

            Local& local = locals[localCount++];
            local.name = name;
            local.depth = scopeDepth;
        }

        void defineVariable(size_t globalIndex, std::string_view name)
        {
            if(scopeDepth == 0)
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

            for(int localIndex = localCount - 1; localIndex >= 0; localIndex--)
            {
                Local& local = locals[localIndex];
                if(local.depth != -1 && local.depth < scopeDepth)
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

            ObjectFunction* newFunction = new ObjectFunction{internString(name)};

            Function currentFunction{&newFunction->getChunk(), function};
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

            emitByte(Opcode::CONSTANT_NULL);
            emitByte(Opcode::RETURN);

            endScope();

            function = function->enclosing;
            functionCount--;

            writeConstant(Value{reinterpret_cast<Object*>(newFunction)}, previous.line);
            defineVariable(globalIndex, name);
        }

        void declaration()
        {
            if(match(TokenType::Fun))
                functionDeclaration();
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

        unordered_map<std::string_view, ObjectString*> stringsMap;

        static constexpr const size_t MAXIMUM_LOCAL_VARIABLES = 256;
        Local locals[MAXIMUM_LOCAL_VARIABLES];
        int localCount = 0;
        int scopeDepth = 0;

        Loop* currentLoop{nullptr};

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
