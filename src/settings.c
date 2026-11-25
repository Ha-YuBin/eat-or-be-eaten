/* settings.c - 설정(닉네임, 소리) 저장과 불러오기 (담당: 하유빈)
 * settings.txt 파일에 한 줄에 하나씩 저장해서
 * 게임을 껐다 켜도 설정이 남아 있게 한다.
 *   name=PLAYER
 *   sound=1
 * 사용하는 시스템 콜: open, read, write, close */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "game.h"

#define SETTINGS_FILE "settings.txt"

/* 설정 불러오기: 파일이 없거나 항목이 없으면 기본값 (PLAYER, 소리 켬) */
void settings_load(char *name, int size, int *sound)
{
    char buf[256];
    strncpy(name, "PLAYER", (size_t)size - 1);
    name[size - 1] = '\0';
    *sound = 1;

    int fd = open(SETTINGS_FILE, O_RDONLY);
    if (fd < 0)
        return;                         /* 처음 실행이면 파일이 없음 -> 기본값 */
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0)
        return;
    buf[n] = '\0';

    /* 한 줄씩 잘라서 "키=값" 확인 */
    char *line = buf;
    while (line != NULL && *line != '\0') {
        char *next = strchr(line, '\n');
        if (next != NULL)
            *next++ = '\0';
        line[strcspn(line, "\r")] = '\0';

        if (strncmp(line, "name=", 5) == 0 && line[5] != '\0') {
            strncpy(name, line + 5, (size_t)size - 1);
            name[size - 1] = '\0';
        } else if (strncmp(line, "sound=", 6) == 0) {
            *sound = (line[6] != '0');
        }
        line = next;
    }
}

/* 설정 저장: 파일을 새로 쓰기(O_TRUNC)로 열어서 덮어씀 */
void settings_save(const char *name, int sound)
{
    char buf[64];
    int len = snprintf(buf, sizeof(buf), "name=%s\nsound=%d\n", name, sound ? 1 : 0);
    if (len < 0 || len >= (int)sizeof(buf))
        return;

    int fd = open(SETTINGS_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return;
    write(fd, buf, (size_t)len);
    close(fd);
}