// main.cpp — 最小入口：退出码直接来自命令层
#include <iostream>

#include "file2.h"

int main(int argc, char* argv[])
{
    n_file2::Cfile2 app;
    return app.deal_cmd(argc, argv);
}
