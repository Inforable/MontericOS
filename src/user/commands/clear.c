#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/stdio.h"

int cmd_clear(int argc, char **argv)
{
    if (argc > 0)
    {
        char error_msg[13] = "Usage: clear\n";
        fputs(error_msg, stderr);
        return 1;
    }
    (void)argv;
    syscall(SYS_CLS, 0, 0, 0);

    return 0;
}