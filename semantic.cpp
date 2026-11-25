#include <cstdlib>
#include <cctype>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace std;

struct Token
{
    string type;
    string text;
    int line;
};

struct Type
{
    string name;

    bool operator==(const Type& other) const
    {
        return name == other.name;
    }

    bool operator!=(const Type& other) const
    {
        return !(*this == other);
    }
};

struct Function
{
    Type result;
    vector<Type> parameters;
    bool defined;
};

struct Expression
{
    Type type;
    bool assignable;
};

const Type INT_TYPE = {"int32"};
const Type FLOAT_TYPE = {"float32"};
const Type STRING_TYPE = {"string"};
const Type BOOL_TYPE = {"bool"};
const Type UNKNOWN_TYPE = {"unknown"};

vector<Token> tokens;
size_t current = 0;
int lastLine = 1;
int semanticErrors = 0;
map<string, map<string, Type> > structures;
map<string, Function> functions;
map<string, Type> globals;
vector<map<string, Type> > scopes;
Type currentReturnType = UNKNOWN_TYPE;
bool inFunction = false;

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
    return current < tokens.size() ? &tokens[current] : NULL;
}

bool check(const string& text)
{
    return peek() != NULL && peek()->text == text;
}

bool isName()
{
    return peek() != NULL &&
           (peek()->type == "IDENTIFIER" || peek()->text == "main");
}

bool accept(const string& text)
{
    if (!check(text))
        return false;
    current++;
    return true;
}

void syntaxError(const string& message)
{
    int line = peek() == NULL ? lastLine : peek()->line;
    cerr << "Syntax error on line " << line << ": " << message << ".\n";
    exit(1);
}

void expect(const string& text)
{
    if (!accept(text))
        syntaxError("expected '" + text + "'");
}

string expectName()
{
    if (!isName())
        syntaxError("expected an identifier");
    return tokens[current++].text;
}

void reportError(const string& message)
{
    int line = peek() == NULL ? lastLine : peek()->line;
    cerr << "Semantic error on line " << line << ": " << message << ".\n";
    semanticErrors++;
}

bool isNumeric(const Type& type)
{
    return type == INT_TYPE || type == FLOAT_TYPE;
}

bool isKnownType(const Type& type)
{
    return isNumeric(type) || structures.find(type.name) != structures.end();
}

bool canAssign(const Type& destination, const Type& source)
{
    return destination == source ||
           (destination == FLOAT_TYPE && source == INT_TYPE) ||
           source == UNKNOWN_TYPE;
}

Type parseType()
{
    if (accept("int32"))
        return INT_TYPE;
    if (accept("float32"))
        return FLOAT_TYPE;
    if (accept("struct"))
    {
        string name = expectName();
        if (structures.find(name) == structures.end())
            reportError("structure '" + name + "' has not been declared");
        Type type = {name};
        return type;
    }
    syntaxError("expected a type name");
    return UNKNOWN_TYPE;
}

void addVariable(const string& name, const Type& type)
{
    map<string, Type>& scope = scopes.empty() ? globals : scopes.back();
    if (scope.find(name) != scope.end())
        reportError("duplicate declaration of '" + name + "'");
    else
        scope[name] = type;
}

Type findVariable(const string& name)
{
    for (size_t i = scopes.size(); i > 0; i--)
    {
        map<string, Type>::const_iterator found =
            scopes[i - 1].find(name);
        if (found != scopes[i - 1].end())
            return found->second;
    }

    map<string, Type>::const_iterator found = globals.find(name);
    if (found != globals.end())
        return found->second;

    reportError("variable '" + name + "' has not been declared");
    return UNKNOWN_TYPE;
}

bool startsType()
{
    return check("int32") || check("float32") || check("struct");
}

void parseExpression();
void parseBlock(bool createScope = true);

Expression parseExpressionWithType();

vector<Type> readArguments()
{
    vector<Type> arguments;
    if (!check(")"))
    {
        arguments.push_back(parseExpressionWithType().type);
        while (accept(","))
            arguments.push_back(parseExpressionWithType().type);
    }
    expect(")");
    return arguments;
}

Expression parseNamedValue(bool allowCall)
{
    string name = expectName();
    Expression value;
    value.assignable = false;

    if (allowCall && accept("("))
    {
        vector<Type> arguments = readArguments();
        map<string, Function>::const_iterator function = functions.find(name);
        if (function == functions.end())
        {
            reportError("function '" + name + "' has not been declared");
            value.type = UNKNOWN_TYPE;
        }
        else
        {
            value.type = function->second.result;
            if (arguments.size() != function->second.parameters.size())
                reportError("function '" + name + "' called with the wrong number of arguments");
            else
            {
                for (size_t i = 0; i < arguments.size(); i++)
                {
                    if (!canAssign(function->second.parameters[i], arguments[i]))
                        reportError("argument " + to_string(i + 1) +
                                    " of function '" + name + "' has an incompatible type");
                }
            }
        }
    }
    else
    {
        value.type = findVariable(name);
        value.assignable = true;
    }

    while (accept("."))
    {
        string field = expectName();
        map<string, map<string, Type> >::const_iterator structure =
            structures.find(value.type.name);
        if (structure == structures.end())
        {
            reportError("member access requires a structure value");
            value.type = UNKNOWN_TYPE;
            value.assignable = false;
        }
        else
        {
            map<string, Type>::const_iterator member =
                structure->second.find(field);
            if (member == structure->second.end())
            {
                reportError("structure '" + value.type.name +
                            "' has no field named '" + field + "'");
                value.type = UNKNOWN_TYPE;
                value.assignable = false;
            }
            else
                value.type = member->second;
        }
    }

    return value;
}

Expression parsePrimary()
{
    if (peek() == NULL)
        syntaxError("expected an expression");

    Expression result;
    result.assignable = false;
    if (peek()->type == "INTEGER")
    {
        current++;
        result.type = INT_TYPE;
        return result;
    }
    if (peek()->type == "FLOAT")
    {
        current++;
        result.type = FLOAT_TYPE;
        return result;
    }
    if (peek()->type == "STRING")
    {
        current++;
        result.type = STRING_TYPE;
        return result;
    }
    if (isName())
        return parseNamedValue(true);
    if (accept("("))
    {
        result = parseExpressionWithType();
        expect(")");
        result.assignable = false;
        return result;
    }

    syntaxError("expected a number, string, identifier, or '('");
    result.type = UNKNOWN_TYPE;
    return result;
}

Expression parseUnary()
{
    if (accept("!") || accept("-") || accept("+"))
    {
        string op = tokens[current - 1].text;
        Expression operand = parseUnary();
        if (op == "!")
        {
            if (operand.type != BOOL_TYPE && operand.type != UNKNOWN_TYPE)
                reportError("operator '!' requires a boolean expression");
            operand.type = BOOL_TYPE;
        }
        else if (!isNumeric(operand.type) && operand.type != UNKNOWN_TYPE)
            reportError("unary '" + op + "' requires a numeric expression");
        operand.assignable = false;
        return operand;
    }
    return parsePrimary();
}

Expression combine(Expression left, const string& op, Expression right)
{
    Expression result;
    result.assignable = false;

    if (op == "&&" || op == "||")
    {
        if ((left.type != BOOL_TYPE && left.type != UNKNOWN_TYPE) ||
            (right.type != BOOL_TYPE && right.type != UNKNOWN_TYPE))
            reportError("logical operators require boolean expressions");
        result.type = BOOL_TYPE;
    }
    else if (op == "==" || op == "!=")
    {
        if (left.type != UNKNOWN_TYPE && right.type != UNKNOWN_TYPE &&
            left.type != right.type &&
            !(isNumeric(left.type) && isNumeric(right.type)))
            reportError("equality operands have incompatible types");
        result.type = BOOL_TYPE;
    }
    else if (op == "<" || op == ">" || op == "<=" || op == ">=")
    {
        if ((!isNumeric(left.type) || !isNumeric(right.type)) &&
            left.type != UNKNOWN_TYPE && right.type != UNKNOWN_TYPE)
            reportError("relational operators require numeric operands");
        result.type = BOOL_TYPE;
    }
    else
    {
        if ((!isNumeric(left.type) || !isNumeric(right.type)) &&
            left.type != UNKNOWN_TYPE && right.type != UNKNOWN_TYPE)
            reportError("arithmetic operators require numeric operands");
        if (op == "%" && left.type != INT_TYPE && left.type != UNKNOWN_TYPE)
            reportError("operator '%' requires integer operands");
        if (op == "%" && right.type != INT_TYPE && right.type != UNKNOWN_TYPE)
            reportError("operator '%' requires integer operands");
        result.type = left.type == FLOAT_TYPE || right.type == FLOAT_TYPE
                          ? FLOAT_TYPE
                          : INT_TYPE;
    }

    return result;
}

Expression parseMultiplication()
{
    Expression left = parseUnary();
    while (check("*") || check("/") || check("%"))
    {
        string op = tokens[current++].text;
        left = combine(left, op, parseUnary());
    }
    return left;
}

Expression parseAddition()
{
    Expression left = parseMultiplication();
    while (check("+") || check("-"))
    {
        string op = tokens[current++].text;
        left = combine(left, op, parseMultiplication());
    }
    return left;
}

Expression parseRelational()
{
    Expression left = parseAddition();
    while (check("<") || check(">") || check("<=") || check(">="))
    {
        string op = tokens[current++].text;
        left = combine(left, op, parseAddition());
    }
    return left;
}

Expression parseEquality()
{
    Expression left = parseRelational();
    while (check("==") || check("!="))
    {
        string op = tokens[current++].text;
        left = combine(left, op, parseRelational());
    }
    return left;
}

Expression parseLogicalAnd()
{
    Expression left = parseEquality();
    while (accept("&&"))
        left = combine(left, "&&", parseEquality());
    return left;
}

Expression parseExpressionWithType()
{
    Expression left = parseLogicalAnd();
    while (accept("||"))
        left = combine(left, "||", parseLogicalAnd());
    return left;
}

void parseExpression()
{
    parseExpressionWithType();
}

void parseVariableTail(const Type& type, const string& firstName)
{
    string name = firstName;
    while (true)
    {
        if (!isKnownType(type))
            reportError("variable '" + name + "' uses an unknown type");
        addVariable(name, type);

        if (accept("=") || accept("medalo"))
        {
            Type value = parseExpressionWithType().type;
            if (!canAssign(type, value))
                reportError("cannot assign an incompatible value to '" + name + "'");
        }

        if (!accept(","))
            break;
        name = expectName();
    }
    expect(";");
}

void parseStructDeclaration()
{
    expect("struct");
    string name = expectName();
    expect("shru");

    bool duplicate = structures.find(name) != structures.end();
    if (duplicate)
        reportError("duplicate structure declaration '" + name + "'");
    else
        structures[name] = map<string, Type>();

    while (!check("khatam"))
    {
        if (peek() == NULL)
            syntaxError("expected 'khatam' to end the structure");
        Type fieldType = parseType();
        string fieldName = expectName();
        map<string, Type>& fields = structures[name];
        if (fields.find(fieldName) != fields.end())
            reportError("duplicate field '" + fieldName + "' in structure '" + name + "'");
        else
            fields[fieldName] = fieldType;
        expect(";");
    }

    expect("khatam");
    expect(";");
}

void parseFunctionOrGlobal()
{
    Type type = parseType();
    string name = expectName();

    if (!accept("("))
    {
        parseVariableTail(type, name);
        return;
    }

    vector<Type> parameters;
    vector<string> parameterNames;
    if (!check(")"))
    {
        do
        {
            Type parameterType = parseType();
            string parameterName = expectName();
            if (!isKnownType(parameterType))
                reportError("parameter '" + parameterName + "' uses an unknown type");
            parameters.push_back(parameterType);
            parameterNames.push_back(parameterName);
        } while (accept(","));
    }
    expect(")");

    map<string, Function>::iterator existing = functions.find(name);
    if (existing != functions.end())
    {
        if (existing->second.result != type ||
            existing->second.parameters != parameters)
            reportError("conflicting declaration of function '" + name + "'");
    }
    else
    {
        Function function;
        function.result = type;
        function.parameters = parameters;
        function.defined = false;
        functions[name] = function;
        existing = functions.find(name);
    }

    if (accept(";"))
        return;

    if (existing->second.defined)
        reportError("function '" + name + "' is defined more than once");
    existing->second.defined = true;

    inFunction = true;
    currentReturnType = type;
    scopes.push_back(map<string, Type>());
    for (size_t i = 0; i < parameterNames.size(); i++)
        addVariable(parameterNames[i], parameters[i]);
    parseBlock(false);
    scopes.pop_back();
    inFunction = false;
    currentReturnType = UNKNOWN_TYPE;
}

void parseInput()
{
    expect("parho");
    Expression target = parseNamedValue(false);
    if (!target.assignable)
        reportError("input requires a variable");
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

void parseIf()
{
    expect("agar");
    expect("(");
    Expression condition = parseExpressionWithType();
    if (condition.type != BOOL_TYPE && !isNumeric(condition.type) &&
        condition.type != UNKNOWN_TYPE)
        reportError("if condition must be boolean or numeric");
    expect(")");
    parseBlock();
    if (accept("else"))
        parseBlock();
}

void parseWhile()
{
    expect("jabtak");
    expect("(");
    Expression condition = parseExpressionWithType();
    if (condition.type != BOOL_TYPE && !isNumeric(condition.type) &&
        condition.type != UNKNOWN_TYPE)
        reportError("while condition must be boolean or numeric");
    expect(")");
    parseBlock();
}

void parseIdentifierStatement()
{
    Expression target = parseNamedValue(true);
    if (!target.assignable)
    {
        expect(";");
        return;
    }

    if (!accept("medalo") && !accept("="))
        syntaxError("expected an assignment operator");
    Type value = parseExpressionWithType().type;
    if (!canAssign(target.type, value))
        reportError("assignment has incompatible types");
    expect(";");
}

void parseStatement()
{
    if (startsType())
    {
        Type type = parseType();
        string name = expectName();
        parseVariableTail(type, name);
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
        if (!inFunction)
            reportError("return statement is outside a function");
        Type value = parseExpressionWithType().type;
        if (!canAssign(currentReturnType, value))
            reportError("return value has an incompatible type");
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

void parseBlock(bool createScope)
{
    expect("shru");
    if (createScope)
        scopes.push_back(map<string, Type>());
    while (!check("khatam"))
    {
        if (peek() == NULL)
            syntaxError("expected 'khatam' to end the block");
        parseStatement();
    }
    expect("khatam");
    if (createScope)
        scopes.pop_back();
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
    if (semanticErrors != 0)
    {
        cerr << semanticErrors << " semantic error(s).\n";
        return 1;
    }

    cout << "Semantic analysis is correct.\n";
    return 0;
}
