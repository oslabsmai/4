#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

int ask_name(char **name, size_t *capacity, const char *prompt) {
  fputs(prompt, stdout);
  fflush(stdout);
  ssize_t n = getline(name, capacity, stdin);
  if (n <= 0)
    return -1;
  if ((*name)[n - 1] == '\n')
    (*name)[--n] = '\0';
  return n == 0 ? -1 : 0;
}

int append_line(int fd, size_t *size, const char *line, size_t length) {
  size_t total = *size + length + 1;
  if (ftruncate(fd, (off_t)total) < 0) {
    perror("ftruncate");
    return -1;
  }
  char *data = mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (data == MAP_FAILED) {
    perror("mmap");
    return -1;
  }
  memcpy(data + *size, line, length);
  data[total - 1] = '\n';
  *size = total;
  if (munmap(data, total) < 0) {
    perror("munmap");
    return -1;
  }
  return 0;
}

pid_t spawn(const char *child, const char *input, const char *output) {
  int fd = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) {
    perror(output);
    return -1;
  }
  pid_t pid = fork();
  if (pid < 0)
    perror("fork");
  if (pid == 0) {
    if (dup2(fd, STDOUT_FILENO) < 0) {
      perror("dup2");
      _exit(1);
    }
    if (fd != STDOUT_FILENO)
      close(fd);
    execl(child, child, input, (char *)NULL);
    perror(child);
    _exit(1);
  }
  close(fd);
  return pid;
}

int fill_files(int fd[2]) {
  char *line = NULL;
  size_t capacity = 0, sizes[2] = {0, 0};
  ssize_t n;
  int result = 0;

  while ((n = getline(&line, &capacity, stdin)) >= 0) {
    if (n > 0 && line[n - 1] == '\n')
      n--;
    int i = n > 10;
    if (append_line(fd[i], &sizes[i], line, (size_t)n) < 0) {
      result = 1;
      break;
    }
  }
  if (ferror(stdin)) {
    fputs("input error\n", stderr);
    result = 1;
  }
  free(line);
  return result;
}

int main(int argc, char **argv) {
  const char *child = argc > 1 ? argv[1] : "./child";
  char paths[2][32] = {"/tmp/osl4-a-XXXXXX", "/tmp/osl4-b-XXXXXX"};
  char *names[2] = {NULL, NULL};
  size_t caps[2] = {0, 0};
  int fd[2] = {-1, -1}, created[2] = {0, 0};
  pid_t pid[2] = {-1, -1};
  int result = 0;

  if (ask_name(&names[0], &caps[0], "file name 1: ") < 0 ||
      ask_name(&names[1], &caps[1], "file name 2: ") < 0) {
    fputs("empty file name\n", stderr);
    result = 1;
  } else if (strcmp(names[0], names[1]) == 0) {
    fputs("file names must differ\n", stderr);
    result = 1;
  }

  for (int i = 0; i < 2 && result == 0; i++) {
    fd[i] = mkstemp(paths[i]);
    if (fd[i] < 0) {
      perror("mkstemp");
      result = 1;
    } else {
      created[i] = 1;
    }
  }
  if (result == 0)
    result = fill_files(fd);

  for (int i = 0; i < 2; i++) {
    if (fd[i] >= 0 && close(fd[i]) < 0) {
      perror("close");
      result = 1;
    }
  }

  for (int i = 0; i < 2 && result == 0; i++) {
    pid[i] = spawn(child, paths[i], names[i]);
    if (pid[i] < 0)
      result = 1;
  }

  for (int i = 0; i < 2; i++) {
    if (pid[i] > 0) {
      int status;
      pid_t waited;
      do {
        waited = waitpid(pid[i], &status, 0);
      } while (waited < 0 && errno == EINTR);
      if (waited < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fputs("child failed\n", stderr);
        result = 1;
      }
    }
    if (created[i] && unlink(paths[i]) < 0) {
      perror("unlink");
      result = 1;
    }
    free(names[i]);
  }
  return result;
}
