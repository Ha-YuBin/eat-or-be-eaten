/* input.c - 입력 스레드와 키 대기열
 * 입력 스레드가 키보드를 계속 읽어서 대기열(원형 버퍼)에 넣고,
 * 메인 스레드는 메뉴/게임/리더보드 어디서든 input_get()으로 꺼내 쓴다.
 * 대기열은 두 스레드가 같이 쓰므로 별도의 mutex로 보호한다. */
#include <pthread.h>
#include <unistd.h>
#include "game.h"

#define QUEUE_SIZE 64

static int queue[QUEUE_SIZE];
static int head = 0;                /* 다음에 꺼낼 위치 */
static int tail = 0;                /* 다음에 넣을 위치 */
static pthread_mutex_t queue_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t input_thread;

/* 입력 스레드: 키가 들어오면 대기열에 넣기를 프로그램이 끝날 때까지 반복 */
static void *input_thread_func(void *arg)
{
    (void)arg;
    for (;;) {
        int k = read_key();
        if (k == -1) {
            usleep(5000);           /* 키가 없으면 5ms 쉬고 다시 확인 (CPU 낭비 방지) */
            continue;
        }

        pthread_mutex_lock(&queue_lock);
        int next = (tail + 1) % QUEUE_SIZE;
        if (next != head) {         /* 대기열이 꽉 차면 그 키는 버림 */
            queue[tail] = k;
            tail = next;
        }
        pthread_mutex_unlock(&queue_lock);
    }
    return NULL;
}

/* 입력 스레드 시작: 프로그램 시작할 때 한 번만 호출
 * (SIGALRM은 main.c에서 막은 상태로 호출하므로 이 스레드는 SIGALRM을 받지 않음) */
void input_start(void)
{
    pthread_create(&input_thread, NULL, input_thread_func, NULL);
}

/* 대기열에서 키 하나 꺼내기, 없으면 -1 */
int input_get(void)
{
    int k = -1;
    pthread_mutex_lock(&queue_lock);
    if (head != tail) {
        k = queue[head];
        head = (head + 1) % QUEUE_SIZE;
    }
    pthread_mutex_unlock(&queue_lock);
    return k;
}