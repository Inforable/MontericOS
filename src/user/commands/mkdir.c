#include "header/user/command.h"
#include "header/user/syscall.h"

int cmd_mkdir(int argc, char **argv)
{
  if (argc < 1)
  {
    set_text_color(stderr, BIOS_RED);
    fputs("Usage: mkdir <folder_name>\n", stderr);
    return -1;
  }

  if (strcmp(argv[0], "..") == 0 || strcmp(argv[0], "/") == 0 || strcmp(argv[0], ".") == 0)
  {
    set_text_color(stderr, BIOS_RED);
    fputs("Name cannot be .., ., or /\n", stderr);
    return -1;
  }

  char c;
  for (int i = 0; (c = argv[0][i]) != '\0'; i++)
  {
    if (c == '\\' || c == '/')
    {
      set_text_color(stderr, BIOS_RED);
      fputs("Name cannot contain \\ or /\n", stderr);
      return -1;
    }
  }

  struct BlockBuffer buf;
  struct EXT2DriverRequest req = {
      .buf = &buf,
      .buffer_size = sizeof(buf),
      .parent_inode = state.current_dir_inode,
      .name = argv[0],
      .name_len = strlen(argv[0]),
      .is_directory = true,
  };

  int8_t result;
  syscall(SYS_READ_DIR, (uint32_t)&req, (uint32_t)&result, 0); // baca dulu cek ada ato kaga

  if (result == 0)
  {
    set_text_color(stderr, BIOS_RED);
    fputs("mkdir: a folder with a same name has existed: ", stderr);
    fputs(argv[0], stderr);
    fputs("\n", stderr);
    return 1;
  }

  syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&result, 0);

  if (result != 0)
  {
    if (result == -1)
    {
      set_text_color(stderr, BIOS_RED);
      fputs("mkdir: failed to create directory: ", stderr);
    }
    else if (result == 2)
    {
      set_text_color(stderr, BIOS_RED);
      fputs("mkdir: invalid current directory, cannot create: ", stderr);
    }
    fputs(argv[0], stderr);
    fputs("\n", stderr);
    return 1;
  }

  if (result == 0)
  {
    return 0;
  }

  set_text_color(stderr, BIOS_RED);
  fputs("mkdir: Internal error in mkdir command\n", stderr);
  return 1;
}