#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

struct Token
{
    string type;
    string text;
    int line;
};

string unescapeText(const string& text)
{
    string result;

    for (size_t i = 0; i < text.size(); i++)
    {
        if (text[i] == '\\' && i + 1 < text.size())
        {
            i++;
            if (text[i] == 't')
                result += '\t';
            else if (text[i] == 'n')
                result += '\n';
            else if (text[i] == 'r')
                result += '\r';
            else
                result += text[i];
        }
        else
            result += text[i];
    }

    return result;
}

bool loadTokens(const string& fileName, vector<Token>& tokens)
{
    ifstream file(fileName.c_str());
    if (!file)
    {
        cerr << "Error: could not open token file '" << fileName << "'.\n";
        return false;
    }

    string row;
    int rowNumber = 0;
    while (getline(file, row))
    {
        rowNumber++;
        size_t firstTab = row.find('\t');
        size_t secondTab = firstTab == string::npos
                               ? string::npos
                               : row.find('\t', firstTab + 1);
        if (firstTab == string::npos || secondTab == string::npos)
        {
            cerr << "Error: invalid token format on token-file line "
                 << rowNumber << ". Expected TYPE<TAB>LINE<TAB>LEXEME.\n";
            return false;
        }

        string lineText = row.substr(firstTab + 1, secondTab - firstTab - 1);
        int tokenLine = 0;
        bool validLine = !lineText.empty();
        for (size_t i = 0; i < lineText.size(); i++)
        {
            if (!isdigit(static_cast<unsigned char>(lineText[i])))
                validLine = false;
            else
                tokenLine = tokenLine * 10 + (lineText[i] - '0');
        }
        if (!validLine || tokenLine < 1)
        {
            cerr << "Error: invalid line number on token-file line "
                 << rowNumber << ".\n";
            return false;
        }

        Token token;
        token.type = row.substr(0, firstTab);
        token.line = tokenLine;
        token.text = unescapeText(row.substr(secondTab + 1));
        tokens.push_back(token);
    }

    if (!file.eof())
    {
        cerr << "Error: could not read token file '" << fileName << "'.\n";
        return false;
    }
    return true;
}

class CodeGenerator
{
public:
    explicit CodeGenerator(const vector<Token>& input)
        : tokens(input), current(0), lastLine(input.empty() ? 1 : input.back().line),
          nextTemporary(1), nextLabel(1)
    {
    }

    void generate(ostream& output)
    {
        out = &output;
        while (peek() != NULL)
        {
            if (check("struct") && current + 2 < tokens.size() &&
                tokens[current + 2].text == "shru")
                parseStructDeclaration();
            else if (startsType())
                parseFunctionOrGlobal();
            else
                syntaxError("expected a structure, function, or global declaration");
        }
    }

private:
    const vector<Token>& tokens;
    size_t current;
    int lastLine;
    int nextTemporary;
    int nextLabel;
    ostream* out;

    const Token* peek() const
    {
        return current < tokens.size()
                   ? &tokens[current]
                   : NULL;
    }

    bool check(const string& text) const
    {
        return current < tokens.size() && tokens[current].text == text;
    }

    bool accept(const string& text)
    {
        if (!check(text))
            return false;
        current++;
        return true;
    }

    bool isName() const
    {
        return current < tokens.size() &&
               (tokens[current].type == "IDENTIFIER" ||
                tokens[current].text == "main");
    }

    string expectName()
    {
        if (!isName())
            syntaxError("expected an identifier");
        return tokens[current++].text;
    }

    bool startsType() const
    {
        return check("int32") || check("float32") || check("struct");
    }

    void syntaxError(const string& message) const
    {
        int line = current < tokens.size() ? tokens[current].line : lastLine;
        ostringstream error;
        error << "Syntax error on line " << line << ": " << message << ".";
        throw runtime_error(error.str());
    }

    void expect(const string& text)
    {
        if (!accept(text))
            syntaxError("expected '" + text + "'");
    }

    void parseType()
    {
        if (accept("int32") || accept("float32"))
            return;
        if (accept("struct"))
        {
            expectName();
            return;
        }
        syntaxError("expected a type name");
    }

    string newTemporary()
    {
        ostringstream name;
        name << "t" << nextTemporary++;
        return name.str();
    }

    string newLabel()
    {
        ostringstream name;
        name << "L" << nextLabel++;
        return name.str();
    }

    void parseStructDeclaration()
    {
        expect("struct");
        expectName();
        expect("shru");
        while (!check("khatam"))
        {
            if (peek() == NULL)
                syntaxError("expected 'khatam' to end the structure");
            parseType();
            expectName();
            expect(";");
        }
        expect("khatam");
        expect(";");
    }

    void parseFunctionOrGlobal()
    {
        parseType();
        string name = expectName();
        if (accept("("))
        {
            vector<string> parameters;
            if (!check(")"))
            {
                do
                {
                    parseType();
                    parameters.push_back(expectName());
                } while (accept(","));
            }
            expect(")");

            if (accept(";"))
                return;

            *out << "\nfunction " << name << ":\n";
            for (size_t i = 0; i < parameters.size(); i++)
                *out << "  " << parameters[i] << " = param " << i + 1 << "\n";
            parseBlock();
            *out << "end function " << name << "\n";
            return;
        }

        parseVariableTail(name, true);
    }

    void parseVariableTail(const string& firstName, bool global)
    {
        string name = firstName;
        while (true)
        {
            *out << (global ? "global " : "  var ") << name << "\n";
            if (accept("=") || accept("medalo"))
            {
                string value = parseExpression();
                *out << (global ? "" : "  ") << name << " = "
                     << value << "\n";
            }
            if (!accept(","))
                break;
            name = expectName();
        }
        expect(";");
    }

    void parseBlock()
    {
        expect("shru");
        while (!check("khatam"))
        {
            if (peek() == NULL)
                syntaxError("expected 'khatam' to end the block");
            parseStatement();
        }
        expect("khatam");
    }

    void parseStatement()
    {
        if (startsType())
        {
            parseType();
            parseVariableTail(expectName(), false);
            return;
        }

        if (accept("agar"))
        {
            parseIf();
            return;
        }
        if (accept("jabtak"))
        {
            parseWhile();
            return;
        }
        if (accept("likho"))
        {
            parseOutput();
            return;
        }
        if (accept("parho"))
        {
            parseInput();
            return;
        }
        if (accept("return"))
        {
            string value = parseExpression();
            *out << "  return " << value << "\n";
            expect(";");
            return;
        }
        if (check("shru"))
        {
            parseBlock();
            return;
        }
        if (isName())
        {
            parseIdentifierStatement();
            return;
        }

        syntaxError("expected a statement");
    }

    void parseIf()
    {
        expect("(");
        string condition = parseExpression();
        expect(")");

        string elseLabel = newLabel();
        string endLabel = newLabel();
        *out << "  ifFalse " << condition << " goto " << elseLabel << "\n";
        parseBlock();

        if (accept("else"))
        {
            *out << "  goto " << endLabel << "\n";
            *out << elseLabel << ":\n";
            parseBlock();
            *out << endLabel << ":\n";
        }
        else
            *out << elseLabel << ":\n";
    }

    void parseWhile()
    {
        string conditionLabel = newLabel();
        string endLabel = newLabel();
        *out << conditionLabel << ":\n";
        expect("(");
        string condition = parseExpression();
        expect(")");
        *out << "  ifFalse " << condition << " goto " << endLabel << "\n";
        parseBlock();
        *out << "  goto " << conditionLabel << "\n";
        *out << endLabel << ":\n";
    }

    void parseInput()
    {
        string target = parseVariableReference();
        *out << "  read " << target << "\n";
        expect(";");
    }

    void parseOutput()
    {
        string value = parseExpression();
        *out << "  print " << value << "\n";
        while (accept(","))
        {
            value = parseExpression();
            *out << "  print " << value << "\n";
        }
        expect(";");
    }

    string parseVariableReference()
    {
        string name = expectName();
        while (accept("."))
            name += "." + expectName();
        return name;
    }

    void parseIdentifierStatement()
    {
        string name = expectName();
        if (accept("("))
        {
            parseCallArguments(name, false);
            expect(";");
            return;
        }

        while (accept("."))
            name += "." + expectName();
        if (!accept("medalo") && !accept("="))
            syntaxError("expected an assignment operator");
        string value = parseExpression();
        *out << "  " << name << " = " << value << "\n";
        expect(";");
    }

    string parseExpression()
    {
        return parseLogicalOr();
    }

    string emitBinary(const string& left, const string& op,
                      const string& right)
    {
        int leftValue;
        int rightValue;
        bool leftIsInteger = integerValue(left, leftValue);
        bool rightIsInteger = integerValue(right, rightValue);

        if (leftIsInteger && rightIsInteger)
        {
            long long result = 0;
            bool canFold = true;

            if (op == "+")
                result = static_cast<long long>(leftValue) + rightValue;
            else if (op == "-")
                result = static_cast<long long>(leftValue) - rightValue;
            else if (op == "*")
                result = static_cast<long long>(leftValue) * rightValue;
            else if (op == "/" && rightValue != 0)
                result = static_cast<long long>(leftValue) / rightValue;
            else if (op == "%" && rightValue != 0)
                result = static_cast<long long>(leftValue) % rightValue;
            else if (op == "==")
                result = leftValue == rightValue;
            else if (op == "!=")
                result = leftValue != rightValue;
            else if (op == "<")
                result = leftValue < rightValue;
            else if (op == ">")
                result = leftValue > rightValue;
            else if (op == "<=")
                result = leftValue <= rightValue;
            else if (op == ">=")
                result = leftValue >= rightValue;
            else if (op == "&&")
                result = leftValue != 0 && rightValue != 0;
            else if (op == "||")
                result = leftValue != 0 || rightValue != 0;
            else
                canFold = false;

            if (canFold && result >= INT_MIN && result <= INT_MAX)
                return to_string(result);
        }

        if (op == "+" && rightIsInteger && rightValue == 0)
            return left;
        if (op == "+" && leftIsInteger && leftValue == 0)
            return right;
        if (op == "-" && rightIsInteger && rightValue == 0)
            return left;
        if (op == "*")
        {
            if (leftIsInteger && leftValue == 1)
                return right;
            if (rightIsInteger && rightValue == 1)
                return left;
        }
        if (op == "/" && rightIsInteger && rightValue == 1)
            return left;
        if (op == "%" && rightIsInteger && rightValue == 1)
            return "0";

        string result = newTemporary();
        *out << "  " << result << " = " << left << " " << op << " "
             << right << "\n";
        return result;
    }

    bool integerValue(const string& text, int& value) const
    {
        if (text.empty())
            return false;

        size_t firstDigit = text[0] == '-' ? 1 : 0;
        if (firstDigit == text.size())
            return false;
        for (size_t i = firstDigit; i < text.size(); i++)
        {
            if (!isdigit(static_cast<unsigned char>(text[i])))
                return false;
        }

        errno = 0;
        char* end = NULL;
        long parsed = strtol(text.c_str(), &end, 10);
        if (errno == ERANGE || end == text.c_str() || *end != '\0' ||
            parsed < INT_MIN || parsed > INT_MAX)
            return false;

        value = static_cast<int>(parsed);
        return true;
    }

    string parseLogicalOr()
    {
        string left = parseLogicalAnd();
        while (accept("||"))
            left = emitBinary(left, "||", parseLogicalAnd());
        return left;
    }

    string parseLogicalAnd()
    {
        string left = parseEquality();
        while (accept("&&"))
            left = emitBinary(left, "&&", parseEquality());
        return left;
    }

    string parseEquality()
    {
        string left = parseRelational();
        while (check("==") || check("!="))
        {
            string op = tokens[current++].text;
            left = emitBinary(left, op, parseRelational());
        }
        return left;
    }

    string parseRelational()
    {
        string left = parseAddition();
        while (check("<") || check(">") || check("<=") || check(">="))
        {
            string op = tokens[current++].text;
            left = emitBinary(left, op, parseAddition());
        }
        return left;
    }

    string parseAddition()
    {
        string left = parseMultiplication();
        while (check("+") || check("-"))
        {
            string op = tokens[current++].text;
            left = emitBinary(left, op, parseMultiplication());
        }
        return left;
    }

    string parseMultiplication()
    {
        string left = parseUnary();
        while (check("*") || check("/") || check("%"))
        {
            string op = tokens[current++].text;
            left = emitBinary(left, op, parseUnary());
        }
        return left;
    }

    string parseUnary()
    {
        if (accept("!") || accept("-") || accept("+"))
        {
            string op = tokens[current - 1].text;
            string operand = parseUnary();
            int value;
            if (op == "+")
                return operand;
            if (integerValue(operand, value))
            {
                if (op == "!")
                    return value == 0 ? "1" : "0";
                if (value != INT_MIN)
                    return to_string(-value);
            }
            string result = newTemporary();
            *out << "  " << result << " = " << op << operand << "\n";
            return result;
        }
        return parsePrimary();
    }

    string parsePrimary()
    {
        if (peek() == NULL)
            syntaxError("expected an expression");

        if (peek()->type == "INTEGER" || peek()->type == "FLOAT" ||
            peek()->type == "STRING")
            return tokens[current++].text;

        if (isName())
        {
            string name = expectName();
            if (accept("("))
                name = parseCallArguments(name, true);
            while (accept("."))
                name += "." + expectName();
            return name;
        }

        if (accept("("))
        {
            string expression = parseExpression();
            expect(")");
            return expression;
        }

        syntaxError("expected a number, string, identifier, or '('");
        return "";
    }

    string parseCallArguments(const string& name, bool needsResult)
    {
        vector<string> arguments;
        if (!check(")"))
        {
            do
            {
                string value = parseExpression();
                string captured = newTemporary();
                *out << "  " << captured << " = " << value << "\n";
                arguments.push_back(captured);
            } while (accept(","));
        }
        expect(")");

        for (size_t i = 0; i < arguments.size(); i++)
            *out << "  param " << arguments[i] << "\n";

        string result;
        if (needsResult)
        {
            result = newTemporary();
            *out << "  " << result << " = ";
        }
        else
            *out << "  ";
        *out << "call " << name << ", " << arguments.size() << "\n";
        return result;
    }
};

int main(int argc, char* argv[])
{
    if (argc < 2 || argc > 3)
    {
        cerr << "Usage: " << argv[0]
             << " <tokens.txt> [tac.txt]\n";
        return 1;
    }

    vector<Token> tokens;
    if (!loadTokens(argv[1], tokens))
        return 1;

    ofstream outputFile;
    ostream* output = &cout;
    if (argc == 3)
    {
        outputFile.open(argv[2]);
        if (!outputFile)
        {
            cerr << "Error: could not create TAC file '" << argv[2] << "'.\n";
            return 1;
        }
        output = &outputFile;
    }

    try
    {
        CodeGenerator generator(tokens);
        generator.generate(*output);
    }
    catch (const runtime_error& error)
    {
        cerr << error.what() << "\n";
        return 1;
    }

    if (argc == 3 && !outputFile)
    {
        cerr << "Error: could not finish writing TAC file '" << argv[2]
             << "'.\n";
        return 1;
    }
    return 0;
}
