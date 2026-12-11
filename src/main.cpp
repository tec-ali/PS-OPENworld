#include "app.h"

#include <cstdio>

int main(int, char**)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    App app;
    return app.run();
}
