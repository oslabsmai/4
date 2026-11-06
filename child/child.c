#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s input_file\n", argv[0]);
    return 1;
  }
  int fd = open(argv[1], O_RDONLY);
  if (fd < 0) {
    perror("open");
    return 1;
  }
  struct stat st;
  if (fstat(fd, &st) < 0) {
    perror("fstat");
    close(fd);
    return 1;
  }
  if (st.st_size == 0) {
    close(fd);
    return 0;
  }
  size_t size = (size_t)st.st_size;
  char *data = mmap(NULL, size, PROT_READ, MAP_SHARED, fd, 0);
  if (data == MAP_FAILED) {
    perror("mmap");
    close(fd);
    return 1;
  }
  size_t start = 0;
  for (size_t end = 0; end < size; end++) {
    if (data[end] == '\n') {
      for (size_t j = end; j > start; j--)
        putchar((unsigned char)data[j - 1]);
      putchar('\n');
      start = end + 1;
    }
  }
  int result = 0;
  if (fflush(stdout) == EOF) {
    perror("stdout");
    result = 1;
  }
  if (munmap(data, size) < 0) {
    perror("munmap");
    result = 1;
  }
  if (close(fd) < 0) {
    perror("close");
    result = 1;
  }
  return result;
}
