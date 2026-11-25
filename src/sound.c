/* sound.c - 효과음과 배경음악 (담당: 하유빈)
 *
 * C 언어에는 소리를 내는 기능이 없어서, 리눅스에 있는 재생 프로그램
 * paplay를 실행한다. 셸이 명령어를 실행하는 방법과 똑같이
 *   fork()  -> 나를 복사한 자식 프로세스를 만들고
 *   exec()  -> 자식을 paplay 프로그램으로 바꾸고
 *   wait()  -> 재생이 끝난 자식을 거둔다 (안 하면 좀비 프로세스가 쌓임)
 * 게임(부모)은 기다리지 않고 바로 다음 틱을 진행하므로 화면이 멈추지 않는다.
 *
 * 사용하는 시스템 콜: fork, execlp(execve), open, dup2, close,
 *                    waitpid, kill, sigaction, sigprocmask, getppid, _exit
 *
 * 주의: 이 프로그램은 스레드가 3개인데, fork하면 자식에는 fork를 부른
 * 스레드 하나만 복사된다. 다른 스레드가 잡고 있던 mutex가 잠긴 채로
 * 복사될 수 있으므로, 자식은 시스템 콜만 쓰고 곧바로 exec한다. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include "game.h"

#define PLAYER_CMD "paplay"     /* 재생 프로그램 (pulseaudio-utils 패키지) */
#define MAX_FX     3            /* 동시에 재생할 효과음 최대 개수 */
#define BGM_FILE   "sounds/bgm.wav"

/* 효과음 번호(SND_...) 순서와 같아야 함 */
static const char *const FX_FILE[SND_COUNT] = {
    "sounds/eat.wav",       /* SND_EAT     먹이 *          */
    "sounds/bonus.wav",     /* SND_BONUS   @, 물고기 먹기   */
    "sounds/levelup.wav",   /* SND_LEVELUP 레벨업          */
    "sounds/poison.wav",    /* SND_POISON  독 먹이 x       */
    "sounds/freeze.wav",    /* SND_FREEZE  얼음 아이템 F   */
    "sounds/pop.wav",       /* SND_POP     복어 터짐       */
    "sounds/over.wav",      /* SND_OVER    게임 오버       */
};

static int   enabled    = 1;    /* 설정 메뉴의 Sound ON/OFF */
static int   fx_running = 0;    /* 지금 재생 중인 효과음 자식 수 */
static pid_t bgm_pid    = 0;    /* 배경음악 프로세스 (0이면 없음) */

/* ---------- 자식 프로세스에서만 쓰는 함수 ---------- */

/* 자식의 입력/출력을 /dev/null로 돌림
 * 자식은 부모의 파일 디스크립터(터미널)를 그대로 물려받기 때문에,
 * paplay가 오류 문구를 출력하면 게임 화면이 깨짐 -> 출력을 버림 */
static void silence_output(void)
{
    int fd = open("/dev/null", O_RDWR);
    if (fd < 0)
        return;
    dup2(fd, STDIN_FILENO);
    dup2(fd, STDOUT_FILENO);
    dup2(fd, STDERR_FILENO);
    if (fd > STDERR_FILENO)
        close(fd);
}

/* 자식을 paplay로 바꿈. exec가 성공하면 이 함수에서 돌아오지 않음 */
static void exec_player(const char *file)
{
    execlp(PLAYER_CMD, PLAYER_CMD, file, (char *)NULL);
    _exit(127);     /* exec 실패 (paplay가 없음): 조용히 끝냄 -> 게임은 정상 진행 */
}

/* ---------- 효과음 ---------- */

/* 효과음 재생: 자식 하나를 만들고 바로 돌아옴 (재생 끝을 기다리지 않음) */
void sound_play(int id)
{
    if (!enabled || id < 0 || id >= SND_COUNT)
        return;
    if (fx_running >= MAX_FX)
        return;                         /* 너무 많이 겹치면 이번 소리는 건너뜀 */

    pid_t pid = fork();
    if (pid == 0) {                     /* 자식 */
        silence_output();
        exec_player(FX_FILE[id]);
    }
    if (pid > 0)                        /* 부모 (pid < 0 이면 fork 실패: 소리만 생략) */
        fx_running++;
}

/* 끝난 자식 거두기: 매 틱 호출
 * WNOHANG = 끝난 자식이 없으면 기다리지 않고 바로 돌아옴 -> 게임이 멈추지 않음 */
void sound_reap(void)
{
    pid_t pid;
    while ((pid = waitpid(-1, NULL, WNOHANG)) > 0) {
        if (pid == bgm_pid)
            bgm_pid = 0;                /* 배경음악 프로세스가 스스로 끝남 (재생 실패 등) */
        else if (fx_running > 0)
            fx_running--;
    }
}

/* ---------- 배경음악 ----------
 * 프로세스 구조:  게임 ── 배경음악 관리 프로세스 ── paplay (한 곡 재생)
 * 관리 프로세스가 paplay를 계속 다시 실행해서 음악을 반복한다.
 * 게임이 끝나면 관리 프로세스에 SIGTERM을 보내고, 관리 프로세스는
 * 재생 중인 paplay에도 SIGTERM을 전달한 뒤 끝난다. */

static volatile sig_atomic_t current_player = 0;   /* 관리 프로세스가 실행 중인 paplay */

/* 관리 프로세스의 SIGTERM 처리: 재생 중인 paplay도 같이 끄고 종료 */
static void on_bgm_term(int sig)
{
    (void)sig;
    if (current_player > 0)
        kill((pid_t)current_player, SIGTERM);
    _exit(0);
}

/* 배경음악 관리 프로세스 (자식) - 돌아오지 않음 */
static void bgm_loop(pid_t game_pid)
{
    struct sigaction sa;
    sigset_t term_set, old_set;

    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = on_bgm_term;
    sigaction(SIGTERM, &sa, NULL);
    sa.sa_handler = SIG_DFL;
    sigaction(SIGINT, &sa, NULL);       /* Ctrl+C: 게임과 함께 바로 종료 */

    silence_output();
    sigemptyset(&term_set);
    sigaddset(&term_set, SIGTERM);

    for (;;) {
        if (getppid() != game_pid)
            _exit(0);                   /* 게임이 비정상 종료됨: 음악도 끝냄 */

        /* fork 직후 current_player를 적기 전에 SIGTERM이 오면 paplay를 못 끄므로,
         * 그 사이에는 SIGTERM을 잠깐 막아둠 */
        sigprocmask(SIG_BLOCK, &term_set, &old_set);
        pid_t pid = fork();
        if (pid == 0) {                 /* 손자: SIGTERM 막힘을 풀고 paplay로 바뀜 */
            sigprocmask(SIG_SETMASK, &old_set, NULL);
            exec_player(BGM_FILE);
        }
        if (pid < 0)
            _exit(1);
        current_player = pid;
        sigprocmask(SIG_SETMASK, &old_set, NULL);   /* 이제 SIGTERM 받아도 안전 */

        int status;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
            ;
        current_player = 0;

        /* 재생 실패(파일 없음, paplay 없음)면 반복하지 않고 끝냄 (무한 fork 방지) */
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
            _exit(1);
    }
}

/* 배경음악 시작 (이미 재생 중이면 아무것도 안 함) */
void sound_bgm_start(void)
{
    if (!enabled || bgm_pid > 0)
        return;

    pid_t game_pid = getpid();
    pid_t pid = fork();
    if (pid == 0)
        bgm_loop(game_pid);
    if (pid > 0)
        bgm_pid = pid;
}

/* 배경음악 끄기: 관리 프로세스에 SIGTERM을 보내고 끝날 때까지 기다림 */
void sound_bgm_stop(void)
{
    if (bgm_pid <= 0)
        return;
    kill(bgm_pid, SIGTERM);
    while (waitpid(bgm_pid, NULL, 0) < 0 && errno == EINTR)
        ;                               /* SIGALRM 때문에 끊기면 다시 기다림 */
    bgm_pid = 0;
}

/* 설정 메뉴에서 켜기/끄기 */
void sound_set_enabled(int on)
{
    enabled = on ? 1 : 0;
    if (!enabled)
        sound_bgm_stop();
}

int sound_is_enabled(void)
{
    return enabled;
}
