#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

struct Token
{
    string type;
    string text;
    int line;
};

vector<Token> tokens;
size_t current = 0;
int lastLine = 1;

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

bool loadTokens(const string& fileName)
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
        lastLine = tokenLine;
    }

    if (!file.eof())
    {
        cerr << "Error: could not read token file '" << fileName << "'.\n";
        return false;
    }
    return true;
}

Token* peek()
{
    if (current >= tokens.size())
        return NULL;
    return &tokens[current];
}

bool check(const string& text)
{
    return peek() != NULL && peek()->text == text;
}

bool isNameToken()
{
    return peek() != NULL &&
           (peek()->type == "IDENTIFIER" || peek()->text == "main");
}

bool accept(const string& text)
{
    if (check(text))
    {
        current++;
        return true;
    }
    return false;
}

void syntaxError(const string& message)
{
    int errorLine = peek() == NULL ? lastLine : peek()->line;
    cerr << "Syntax error on line " << errorLine << ": " << message << ".\n";
    exit(1);
}

void expect(const string& text)
{
    if (!accept(text))
        syntaxError("expected '" + text + "'");
}

void expectIdentifier()
{
    if (!isNameToken())
        syntaxError("expected an identifier");
    current++;
}

bool startsType()
{
    return check("int32") || check("float32") || check("struct");
}

void parseType()
{
    if (accept("int32") || accept("float32"))
        return;

    if (accept("struct"))
    {
        expectIdentifier();
        return;
    }

    syntaxError("expected a type name");
}

void parseExpression();
void parseBlock();

void parseArguments()
{
    if (!check(")"))
    {
        parseExpression();
        while (accept(","))
            parseExpression();
    }
    expect(")");
}

void parsePrimary()
{
    if (peek() == NULL)
        syntaxError("expected an expression");

    if (peek()->type == "INTEGER" || peek()->type == "FLOAT" ||
        peek()->type == "STRING")
    {
        current++;
        return;
    }

    if (isNameToken())
    {
        current++;

        if (accept("("))
        {
            parseArguments();
            return;
        }

        while (accept("."))
            expectIdentifier();
        return;
    }

    if (accept("("))
    {
        parseExpression();
        expect(")");
        return;
    }

    syntaxError("expected a number, string, identifier, or '('");
}

void parseUnary()
{
    if (accept("!") || accept("-") || accept("+"))
    {
        parseUnary();
        return;
    }
    parsePrimary();
}

void parseMultiplication()
{
    parseUnary();
    while (check("*") || check("/") || check("%"))
    {
        current++;
        parseUnary();
    }
}

void parseAddition()
{
    parseMultiplication();
    while (check("+") || check("-"))
    {
        current++;
        parseMultiplication();
    }
}

void parseRelational()
{
    parseAddition();
    while (check("<") || check(">") || check("<=") || check(">="))
    {
        current++;
        parseAddition();
    }
}

void parseEquality()
{
    parseRelational();
    while (check("==") || check("!="))
    {
        current++;
        parseRelational();
    }
}

void parseLogicalAnd()
{
    parseEquality();
    while (accept("&&"))
        parseEquality();
}

void parseExpression()
{
    parseLogicalAnd();
    while (accept("||"))
        parseLogicalAnd();
}

void parseVariableDeclaration()
{
    parseType();
    expectIdentifier();

    while (true)
    {
        if (accept("=") || accept("medalo"))
            parseExpression();
        if (!accept(","))
            break;
        expectIdentifier();
    }

    expect(";");
}

void parseStructDeclaration()
{
    expect("struct");
    expectIdentifier();
    expect("shru");

    while (!check("khatam"))
    {
        if (peek() == NULL)
            syntaxError("expected 'khatam' to end the structure");
        parseVariableDeclaration();
    }

    expect("khatam");
    expect(";");
}

void parseParameters()
{
    if (!check(")"))
    {
        parseType();
        expectIdentifier();
        while (accept(","))
        {
            parseType();
            expectIdentifier();
        }
    }
    expect(")");
}

void parseFunctionOrGlobal()
{
    parseType();
    expectIdentifier();

    if (accept("("))
    {
        parseParameters();
        if (accept(";"))
            return;
        parseBlock();
        return;
    }

    while (true)
    {
        if (accept("=") || accept("medalo"))
            parseExpression();
        if (!accept(","))
            break;
        expectIdentifier();
    }
    expect(";");
}

void parseIf()
{
    expect("agar");
    expect("(");
    parseExpression();
    expect(")");
    parseBlock();

    if (accept("else"))
        parseBlock();
}

void parseWhile()
{
    expect("jabtak");
    expect("(");
    parseExpression();
    expect(")");
    parseBlock();
}

void parseInput()
{
    expect("parho");
    expectIdentifier();
    while (accept("."))
        expectIdentifier();
    expect(";");
}

void parseOutput()
{
    expect("likho");
    parseExpression();
    while (accept(","))
        parseExpression();
    expect(";");
}

void parseIdentifierStatement()
{
    expectIdentifier();
    if (accept("("))
    {
        parseArguments();
        expect(";");
        return;
    }

    while (accept("."))
        expectIdentifier();

    if (!accept("medalo") && !accept("="))
        syntaxError("expected an assignment operator");
    parseExpression();
    expect(";");
}

void parseStatement()
{
    if (startsType())
    {
        parseVariableDeclaration();
        return;
    }

    if (check("agar"))
    {
        parseIf();
        return;
    }

    if (check("jabtak"))
    {
        parseWhile();
        return;
    }

    if (check("likho"))
    {
        parseOutput();
        return;
    }

    if (check("parho"))
    {
        parseInput();
        return;
    }

    if (accept("return"))
    {
        parseExpression();
        expect(";");
        return;
    }

    if (check("shru"))
    {
        parseBlock();
        return;
    }

    if (isNameToken())
    {
        parseIdentifierStatement();
        return;
    }

    syntaxError("expected a statement");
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

void parseProgram()
{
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

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        cerr << "Usage: " << argv[0] << " <tokens.txt>\n";
        return 1;
    }

    if (!loadTokens(argv[1]))
        return 1;

    parseProgram();
    cout << "Syntax is correct.\n";
    return 0;
}
