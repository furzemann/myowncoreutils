#include <dirent.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef struct {
  char line[1024];
  off_t size;
  char name[256];
} Entry;

void mode_string(mode_t mode, char *str) {
  if (S_ISDIR(mode))
    str[0] = 'd';
  else if (S_ISLNK(mode))
    str[0] = 'l';
  else if (S_ISCHR(mode))
    str[0] = 'c';
  else if (S_ISBLK(mode))
    str[0] = 'b';
  else if (S_ISFIFO(mode))
    str[0] = 'p';
  else if (S_ISSOCK(mode))
    str[0] = 's';
  else
    str[0] = '-';

  str[1] = (mode & S_IRUSR) ? 'r' : '-';
  str[4] = (mode & S_IRGRP) ? 'r' : '-';
  str[7] = (mode & S_IROTH) ? 'r' : '-';

  str[2] = (mode & S_IWUSR) ? 'w' : '-';
  str[5] = (mode & S_IWGRP) ? 'w' : '-';
  str[8] = (mode & S_IWOTH) ? 'w' : '-';

  str[3] = (mode & S_IXUSR) ? 'x' : '-';
  str[6] = (mode & S_IXGRP) ? 'x' : '-';
  str[9] = (mode & S_IXOTH) ? 'x' : '-';

  str[10] = '\0';
}

void sz(char *out, size_t out_size, long long bytes) {
  const char *units[] = {"B", "K", "M", "G", "T"};

  double size = (double)bytes;
  int unit = 0;

  while (size >= 1024.0 && unit < 4) {
    size /= 1024.0;
    unit++;
  }

  if (unit == 0) {
    snprintf(out, out_size, "%lld%s", bytes, units[unit]);
  } else {
    snprintf(out, out_size, "%.1f%s", size, units[unit]);
  }
}

void get_long_entries(const char *dir, const char *name, Entry *e, int human) {
  char fullpath[4096];
  snprintf(fullpath, sizeof(fullpath), "%s/%s", dir, name);
  struct stat st;
  if (lstat(fullpath, &st) < 0) {
    perror(name);
    return;
  }
  char modes[11];
  mode_string(st.st_mode, modes);

  struct passwd *pw = getpwuid(st.st_uid);
  struct group *gr = getgrgid(st.st_gid);
  const char *user = pw ? pw->pw_name : "?";
  const char *group = gr ? gr->gr_name : "?";
  char timebuff[64];

  struct tm *tm = localtime(&st.st_mtim.tv_sec);
  strftime(timebuff, 64, "%b %e %H:%M", tm);
  if (human) {
    char sizebuf[32];
    sz(sizebuf, 32, (long)st.st_size);
    snprintf(e->line, sizeof(e->line), "%s %lu %s %s %s %s %s", modes,
             (unsigned long)st.st_nlink, user, group, sizebuf, timebuff, name);
  } else {
    snprintf(e->line, sizeof(e->line), "%s %lu %s %s %ld %s %s", modes,
             (unsigned long)st.st_nlink, user, group, (long)st.st_size,
             timebuff, name);
  }
  e->size = st.st_size;
  strncpy(e->name, name, sizeof(e->name));
}

int cmp_size_desc(const void *a, const void *b) {
  const Entry *ea = a;
  const Entry *eb = b;

  if (ea->size < eb->size)
    return 1;
  if (ea->size > eb->size)
    return -1;
  return 0;
}

int cmp_size(const void *a, const void *b) {
  const Entry *ea = a;
  const Entry *eb = b;

  if (ea->size < eb->size)
    return -1;
  if (ea->size > eb->size)
    return 1;
  return 0;
}

int cmp_name(const void *a, const void *b) {
  const Entry *ea = a;
  const Entry *eb = b;

  return strcmp(ea->name, eb->name);
}

int main(int argc, char *argv[]) {
  int hiddenflag = 0;
  int longflag = 0;
  int opt;
  int human = 0;
  int sortflag = 0;
  while ((opt = getopt(argc, argv, "alhsS")) != -1) {
    switch (opt) {
    case 'a':
      hiddenflag = 1;
      break;
    case 'S':
      sortflag = 1;
      break;
    case 's':
      sortflag = 2;
      break;
    case 'l':
      longflag = 1;
      break;
    case 'h':
      human = 1;
      break;
    default:
      fprintf(stderr, "usage: %s [-a] [path]", argv[0]);
      return 1;
    }
  }
  const char *path = (argc > optind) ? argv[optind] : ".";
  DIR *dir = opendir(path);
  if (!dir) {
    perror("opendir");
    return 1;
  }

  struct dirent *entry;
  Entry entries[1024];
  int count = 0;

  while ((entry = readdir(dir)) != NULL) {
    if (entry->d_name[0] == '.' && !hiddenflag)
      continue;
    get_long_entries(path, entry->d_name, &entries[count++], human);
  }
  if (sortflag == 0) {
    qsort(entries, count, sizeof(Entry), cmp_name);
  } else if (sortflag == 1) {
    qsort(entries, count, sizeof(Entry), cmp_size);
  } else if (sortflag == 2) {
    qsort(entries, count, sizeof(Entry), cmp_size_desc);
  }
  for (int i = 0; i < count; i++) {
    if (longflag)
      printf("%s\n", entries[i].line);
    else
      printf("%s\n", entries[i].name);
  }
  return 0;
}
