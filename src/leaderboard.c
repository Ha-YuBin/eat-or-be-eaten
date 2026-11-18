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
    int fd = open(FILE_NAME, O_RDONLY);
    if (fd < 0) {
        printf("\n=== TOP 10 LEADERBOARD ===\n");
        printf("등록된 기록이 없습니다.\n");
        printf("==========================\n\n");
        return;
    }

    ScoreEntry entry;
    int rank = 1;
    printf("\n=== TOP 10 LEADERBOARD ===\n");
    while (rank <= MAX_ENTRIES && read(fd, &entry, sizeof(ScoreEntry)) > 0) {
        printf("%2d위 | %-12s | %d점\n", rank++, entry.name, entry.score);
    }
    printf("==========================\n\n");
    close(fd);
}
