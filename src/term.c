#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <signal.h>
#include "game.h"

static struct termios orig_termios;
static int term_initialized = 0;

/* Ctrl+C (SIGINT) 발생 시 터미널 복구 후 종료 */
static void sigint_handler(int sig) {
    (void)sig;
    term_restore();
    _exit(0);
}

void term_init(void) {
    if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) {
        perror("tcgetattr");
        exit(1);
    }
    term_initialized = 1;

    struct termios raw = orig_termios;
    /* ICANON(엔터 대기) 및 ECHO(입력 문자 출력) 비활성화 */
    raw.c_lflag &= ~(ICANON | ECHO);
    /* VMIN=0, VTIME=0: 키 입력이 없으면 read가 대기하지 않고 즉시 0 반환 */
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == -1) {
        perror("tcsetattr");
        exit(1);
    }

    /* 커서 숨기기 (ANSI Escape Code) */
    write(STDOUT_FILENO, "\033[?25l", 6);

    /* Ctrl+C 핸들러 등록 */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigint_handler;
    sigaction(SIGINT, &sa, NULL);
}

void term_restore(void) {
    if (term_initialized) {
        /* 원본 터미널 설정으로 복구 */
        tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
        /* 커서 재표시 및 ANSI 스타일 초기화 */
        const char *s = "\033[?25h\033[0m\n";
        write(STDOUT_FILENO, s, strlen(s));
    }
}

int read_key(void) {
    unsigned char buf;
    ssize_t n = read(STDIN_FILENO, &buf, 1);
    if (n <= 0) return -1; /* 입력이 없으면 -1 반환 */

    /* 화살표 방향키 (ESC [ A~D) 이스케이프 시퀀스 처리 */
    if (buf == '\033') {
        if (read(STDIN_FILENO, &buf, 1) == 1 && buf == '[') {
            if (read(STDIN_FILENO, &buf, 1) == 1) {
                switch (buf) {
                    case 'A': return K_UP;
                    case 'B': return K_DOWN;
                    case 'C': return K_RIGHT;
                    case 'D': return K_LEFT;
                }
            }
        }
        return -1;
    }

    return buf; /* 일반 문자('w', 'a', 's', 'd', 'q' 등) 반환 */
}
