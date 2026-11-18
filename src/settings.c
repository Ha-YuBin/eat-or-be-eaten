/* settings.c - 설정(닉네임) 저장과 불러오기 (담당: 하유빈)
 * settings.txt 파일에 "name=닉네임" 한 줄로 저장해서
 * 게임을 껐다 켜도 닉네임이 남아 있게 한다.
 * 사용하는 시스템 콜: open, read, write, close */
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "game.h"

#define SETTINGS_FILE "settings.txt"

/* 닉네임 불러오기: 파일이 없거나 비어 있으면 "PLAYER" */
void settings_load(char *name, int size)
{
    char buf[128];
    strncpy(name, "PLAYER", (size_t)size - 1);
    name[size - 1] = '\0';

    int fd = open(SETTINGS_FILE, O_RDONLY);
    if (fd < 0)
        return;                         /* 처음 실행이면 파일이 없음 -> 기본값 */
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0)
        return;
    buf[n] = '\0';

    if (strncmp(buf, "name=", 5) == 0) {
        char *v = buf + 5;
        v[strcspn(v, "\r\n")] = '\0';   /* 줄바꿈 제거 */
        if (v[0] != '\0') {
            strncpy(name, v, (size_t)size - 1);
            name[size - 1] = '\0';
        }
    }
}

/* 닉네임 저장: 파일을 새로 쓰기(O_TRUNC)로 열어서 덮어씀 */
void settings_save(const char *name)
{
    char buf[64];
    int fd = open(SETTINGS_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return;
    int len = 0;
    len += (int)strlen(strcpy(buf, "name="));
    strncat(buf, name, sizeof(buf) - (size_t)len - 2);
    strcat(buf, "\n");
    write(fd, buf, strlen(buf));
    close(fd);
}