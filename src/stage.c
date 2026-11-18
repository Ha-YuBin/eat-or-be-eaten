/* stage.c - stages 폴더에서 맵 파일 읽기 (담당: 하유빈)
 * 사용하는 시스템 콜: opendir, readdir, closedir, stat, open, read, close */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "game.h"

#define STAGE_DIR "stages"

/* 파일 하나를 읽어서 Stage에 채움. 성공하면 1, 실패하면 0
 * 파일 형식: 한 줄에 "키=값" (예: name=Ice Sea), #으로 시작하면 주석 */
static int load_one(const char *path, Stage *st)
{
    char buf[512];
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0)
        return 0;
    buf[n] = '\0';

    /* 기본값 */
    memset(st, 0, sizeof(*st));
    strcpy(st->name, "Unnamed Sea");

    /* 한 줄씩 잘라서 "키=값" 해석 */
    char *save = NULL;
    for (char *line = strtok_r(buf, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        if (line[0] == '#')
            continue;
        if (strncmp(line, "name=", 5) == 0) {
            strncpy(st->name, line + 5, sizeof(st->name) - 1);
            st->name[strcspn(st->name, "\r")] = '\0';   /* 윈도우 줄바꿈 대비 */
        } else if (strncmp(line, "bg=", 3) == 0) {
            st->bg = atoi(line + 3);
        } else if (strncmp(line, "feature=", 8) == 0) {
            st->feature = atoi(line + 8);
        }
    }
    return 1;
}

/* qsort용: 파일 이름 순서(1_, 2_, 3_ ...)로 정렬 */
static int by_name(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* stages 폴더의 .txt 파일을 전부 읽어 list에 채우고, 읽은 개수를 돌려줌 */
int stage_load_all(Stage *list, int max)
{
    DIR *dir = opendir(STAGE_DIR);
    if (dir == NULL)
        return 0;

    /* 1. 폴더 안의 .txt 파일 이름 모으기 */
    char *names[MAX_STAGES];
    int count = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && count < max && count < MAX_STAGES) {
        size_t len = strlen(ent->d_name);
        if (len < 5 || strcmp(ent->d_name + len - 4, ".txt") != 0)
            continue;                   /* .txt가 아니면 건너뜀 */

        char path[300];
        snprintf(path, sizeof(path), "%s/%s", STAGE_DIR, ent->d_name);

        struct stat sb;
        if (stat(path, &sb) != 0 || !S_ISREG(sb.st_mode))
            continue;                   /* 일반 파일이 아니면 건너뜀 */

        names[count++] = strdup(ent->d_name);
    }
    closedir(dir);

    /* 2. 이름 순으로 정렬 (readdir는 순서를 보장하지 않음) */
    qsort(names, (size_t)count, sizeof(names[0]), by_name);

    /* 3. 하나씩 읽기 */
    int loaded = 0;
    for (int i = 0; i < count; i++) {
        char path[300];
        snprintf(path, sizeof(path), "%s/%s", STAGE_DIR, names[i]);
        if (load_one(path, &list[loaded]))
            loaded++;
        free(names[i]);
    }
    return loaded;
}