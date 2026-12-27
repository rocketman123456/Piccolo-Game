#include "launcher.h"

int main(int, char** argv)
{
    return Narusaka::runGame({std::filesystem::absolute(argv[0]).replace_extension(".ini"),
                              "Narusaka Mystery  /  April 1996", "title.mystery", "NarusakaMystery", nullptr});
}
