#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "game.h"

typedef struct {
    char name[16];
    int score;
} ScoreEntry;

#define MAX_ENTRIES 10
#define FILE_NAME "leaderboard.dat"

void leaderboard_add(const char *name, int score) {
    ScoreEntry entries[MAX_ENTRIES + 1];
    int count = 0;

    int fd = open(FILE_NAME, O_RDWR | O_CREAT, 0644);
    if (fd >= 0) {
        /* 기존 데이터 읽기 */
        while (count < MAX_ENTRIES && read(fd, &entries[count], sizeof(ScoreEntry)) > 0) {
            count++;
        }

        /* 새 점수 추가 */
        strncpy(entries[count].name, name, 15);
        entries[count].name[15] = '\0';
        entries[count].score = score;
        count++;

        /* 점수 내림차순 정렬 */
        for (int i = 0; i < count - 1; i++) {
            for (int j = i + 1; j < count; j++) {
                if (entries[i].score < entries[j].score) {
                    ScoreEntry tmp = entries[i];
                    entries[i] = entries[j];
                    entries[j] = tmp;
                }
            }
        }

        if (count > MAX_ENTRIES) count = MAX_ENTRIES;

        /* 파일 처음으로 이동 후 다시 덮어쓰기 */
        lseek(fd, 0, SEEK_SET);
        for (int i = 0; i < count; i++) {
            write(fd, &entries[i], sizeof(ScoreEntry));
        }
        close(fd);
    }
}

void leaderboard_show(void) {
    char row_storage[MAX_ENTRIES + 1][64];
    const char *rows[MAX_ENTRIES + 1];
    int count = 0;
    int fd = open(FILE_NAME, O_RDONLY);
    if (fd < 0) {
        snprintf(row_storage[count], sizeof(row_storage[count]), "No scores yet.");
        rows[count++] = row_storage[0];
    } else {
        ScoreEntry entry;
        while (count < MAX_ENTRIES && read(fd, &entry, sizeof(ScoreEntry)) > 0) {
            snprintf(row_storage[count], sizeof(row_storage[count]),
                     "%2d. %-12s %d pts", count + 1, entry.name, entry.score);
            rows[count] = row_storage[count];
            count++;
        }
        close(fd);
    }

    render_panel("TOP 10 LEADERBOARD", rows, NULL, count, -1,
                 "Press any key to return to menu", "");
}
