#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

using namespace std;

struct Token
{
    string type;
    string text;
    int line;
};

bool isKeyword(const string& word)
{
    return word == "int32" || word == "float32" || word == "struct" ||
           word == "agar" || word == "else" || word == "jabtak" ||
           word == "shru" || word == "khatam" || word == "likho" ||
           word == "parho" || word == "return" || word == "main";
}

string escapeText(const string& text)
{
    string result;
    for (size_t i = 0; i < text.size(); i++)
    {
        if (text[i] == '\\')
            result += "\\\\";
        else if (text[i] == '\t')
            result += "\\t";
        else if (text[i] == '\n')
            result += "\\n";
        else if (text[i] == '\r')
            result += "\\r";
        else
            result += text[i];
    }

    return result;
}

int main(int argc, char* argv[])
{
    if (argc < 2 || argc > 3)
    {
        cerr << "Usage: " << argv[0] << " <source.citu> [tokens.txt]\n";
        return 1;
    }

    string sourceName = argv[1];
    string tokenName = argc == 3 ? argv[2] : "tokens.txt";
    ifstream source(sourceName.c_str());

    if (!source)
    {
        cerr << "Error: could not open source file '" << sourceName << "'.\n";
        return 1;
    }

    string input((istreambuf_iterator<char>(source)), istreambuf_iterator<char>());
    vector<Token> tokens;
    int line = 1;
    int errors = 0;
    size_t i = 0;

    while (i < input.size())
    {
        unsigned char current = static_cast<unsigned char>(input[i]);

        if (isspace(current))
        {
            if (input[i] == '\n')
                line++;
            i++;
            continue;
        }

        if (isalpha(current) || input[i] == '_')
        {
            size_t start = i;
            int tokenLine = line;

            while (i < input.size())
            {
                unsigned char c = static_cast<unsigned char>(input[i]);
                if (!isalnum(c) && input[i] != '_')
                    break;
                i++;
            }

            string word = input.substr(start, i - start);
            string type = isKeyword(word) ? "KEYWORD" : "IDENTIFIER";
            if (word == "medalo")
                type = "OPERATOR";
            tokens.push_back({type, word, tokenLine});
            continue;
        }

        if (isdigit(current))
        {
            size_t start = i;
            int tokenLine = line;

            while (i < input.size() &&
                   isdigit(static_cast<unsigned char>(input[i])))
                i++;

            string type = "INTEGER";
            if (i + 1 < input.size() && input[i] == '.' &&
                isdigit(static_cast<unsigned char>(input[i + 1])))
            {
                type = "FLOAT";
                i++;
                while (i < input.size() &&
                       isdigit(static_cast<unsigned char>(input[i])))
                    i++;
            }

            tokens.push_back({type, input.substr(start, i - start), tokenLine});
            continue;
        }

        if (input[i] == '"')
        {
            int tokenLine = line;
            string text;
            text += input[i++];
            bool closed = false;

            while (i < input.size())
            {
                char c = input[i++];
                text += c;

                if (c == '\n')
                    line++;

                if (c == '\\' && i < input.size())
                {
                    text += input[i];
                    if (input[i] == '\n')
                        line++;
                    i++;
                }
                else if (c == '"')
                {
                    closed = true;
                    break;
                }
                else if (c == '\n')
                {
                    break;
                }
            }

            if (closed)
                tokens.push_back({"STRING", text, tokenLine});
            else
            {
                cerr << "Lexical error on line " << tokenLine
                     << ": unterminated string literal.\n";
                errors++;
            }
            continue;
        }

        int tokenLine = line;
        string twoCharacters;
        if (i + 1 < input.size())
            twoCharacters = input.substr(i, 2);

        if (twoCharacters == "==" || twoCharacters == "!=" ||
            twoCharacters == "<=" || twoCharacters == ">=" ||
            twoCharacters == "&&" || twoCharacters == "||")
        {
            tokens.push_back({"OPERATOR", twoCharacters, tokenLine});
            i += 2;
            continue;
        }

        if (input[i] == '+' || input[i] == '-' || input[i] == '*' ||
            input[i] == '/' || input[i] == '%' || input[i] == '=' ||
            input[i] == '<' || input[i] == '>' || input[i] == '!')
        {
            tokens.push_back({"OPERATOR", string(1, input[i]), tokenLine});
            i++;
            continue;
        }

        if (input[i] == ';' || input[i] == ',' || input[i] == '(' ||
            input[i] == ')' || input[i] == '{' || input[i] == '}' ||
            input[i] == '.')
        {
            tokens.push_back({"PUNCTUATION", string(1, input[i]), tokenLine});
            i++;
            continue;
        }

        cerr << "Lexical error on line " << line << ": invalid character '"
             << input[i] << "'.\n";
        errors++;
        i++;
    }

    if (errors > 0)
    {
        cerr << errors << " lexical error(s); token file was not written.\n";
        return 1;
    }

    ofstream tokenFile(tokenName.c_str());
    if (!tokenFile)
    {
        cerr << "Error: could not create token file '" << tokenName << "'.\n";
        return 1;
    }

    cout << "Tokens (type, line, lexeme):\n";
    for (size_t tokenIndex = 0; tokenIndex < tokens.size(); tokenIndex++)
    {
        const Token& token = tokens[tokenIndex];
        cout << "[" << token.type << "] line " << token.line << ": "
             << token.text << "\n";

        // Token-file format: TYPE<TAB>LINE<TAB>escaped lexeme
        tokenFile << token.type << '\t' << token.line << '\t'
                  << escapeText(token.text) << '\n';
    }

    if (!tokenFile)
    {
        cerr << "Error: could not finish writing token file '" << tokenName
             << "'.\n";
        return 1;
    }

    cout << "Token file written to " << tokenName << ".\n";
    return 0;
}
