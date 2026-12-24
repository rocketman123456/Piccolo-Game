#include "parser/parser.h"

int main(int argc, char* argv[])
{
    if (argc != 3)
    {
        std::cerr << "Usage: PiccoloParser <clang-ast.json> <source-directory>\n";
        return 1;
    }
    try
    {
        MetaParser parser;
        parser.parse(argv[1]);
        parser.generateFiles(argv[2]);
    }
    catch (const std::exception& error)
    {
        std::cerr << "PiccoloParser: " << error.what() << '\n';
        return 1;
    }
}
