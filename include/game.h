#ifndef GAME_H
#define GAME_H

#include <signal.h>
#include <pthread.h>

#define MAP_W 78
#define MAP_H 20
#define TICK_MS 50          /* 0.05초 */

#define MAX_WALLS 8
#define MAX_STAGES 8

#define MAX_FOODS 11
#define MAX_ANIMALS 40
#define INITIAL_FOOD_COUNT 7         /* 게임 시작 시 화면에 놓는 먹이 수 */
#define FOOD_LIFETIME_SECONDS 12     /* 먹히지 않은 먹이가 재배치되기까지의 시간 */

#define ANIMAL_SPAWN_INTERVAL_MS 600 /* 물고기 생성 시도 간격 */
#define ANIMAL_STAGE_SECONDS 30      /* 난이도 단계가 바뀌는 시간 */
#define ANIMAL_MIN_GAP 1             /* 같은 줄에서 물고기 사이에 비워둘 칸 수 */

#define ENERGY_MAX 100                 /* 에너지 최대값 */
#define ENERGY_DRAIN_INTERVAL_TICKS 20 /* 에너지를 1초마다 감소 */
#define ENERGY_DRAIN_PER_LEVEL 1       /* 현재 레벨을 곱할 초당 에너지 감소량 */
#define ENERGY_FOOD_RECOVERY 10        /* 일반 먹이 및 얼음 아이템 회복량 */
#define ENERGY_BONUS_RECOVERY 20       /* 보너스 먹이 회복량 */
#define ENERGY_FISH_RECOVERY 15        /* 약한 물고기를 먹었을 때 회복량 */

#define MAX_PUFFERS 3       /* 화면에 동시에 있을 수 있는 복어 수 */
#define MAX_SPIKES 24       /* 복어 1마리당 가시 8개 x 3마리 */

/* 방향키 코드 (일반 키는 'w','a','s','d','q' 그대로) */
#define K_UP    1001
#define K_DOWN  1002
#define K_LEFT  1003
#define K_RIGHT 1004

typedef struct {
    int x, y;
    int dir;            /* 1 오른쪽으로, -1 왼쪽으로 */
    int level;          /* 1~4 */
    int move_every;     /* 몇 틱마다 한 칸 (작을수록 빠름) */
    int slide_left;     /* 얼음 바다: 남은 미끄러짐 칸 수 */
    int alive;
} Animal;

typedef struct {
    int x, y;
    int dx, dy;             /* 헤엄치는 방향 */
    int face;               /* 1 오른쪽, -1 왼쪽 (그림 방향) */
    int level, score;       /* level 1~4, 점수는 성장/기록에 사용 */
    int energy;             /* 0~ENERGY_MAX, 점수와 분리된 생존 에너지 */
    int swim_left;          /* 남은 헤엄 칸 수 */
    int boost_ticks;        /* @ 부스트 남은 틱 */
} Player;

typedef struct {
    int x, y;
    char type;              /* '*', '@', 'x', 'F' 등 먹이 종류 */
    long expires_tick;      /* 이 틱에 도달하면 먹이를 새 위치로 재배치 */
    int alive;
} Food;

/* 복어: 등장 후 시간이 지나면 부풀다가 터짐 */
typedef struct {
    int x, y;
    int age;                /* 등장 후 지난 틱 */
    int alive;
} Puffer;

/* 복어가 터질 때 8방향으로 날아가는 가시 */
typedef struct {
    int x, y;
    int dx, dy;             /* 날아가는 방향 (-1, 0, 1) */
    int dist;               /* 지금까지 날아간 칸 수 */
    int alive;
} Spike;

/* 스테이지(맵) 정보: stages/ 폴더의 .txt 파일에서 읽어옴 */
typedef struct {
    char name[32];          /* 화면에 보일 이름 */
    int bg;                 /* 배경색 (256색 번호, 0이면 배경색 없음) */
    int feature;            /* 0 기본, 1 오염된 바다, 2 얼음 바다 */
} Stage;

typedef struct {
    Player p[2];
    int players;            /* 1 또는 2 */
    Food foods[MAX_FOODS];
    Animal animals[MAX_ANIMALS];
    Stage stage;            /* 지금 플레이 중인 맵 */
    int wall_x[MAX_WALLS], wall_y[MAX_WALLS];   /* 오염된 바다: 쓰레기 벽 # */
    int n_walls;
    int frozen_ticks;       /* 얼음 바다: F 먹으면 적이 멈추는 남은 틱 */
    Puffer puffers[MAX_PUFFERS];  /* 복어 (단계에 따라 1~3마리) */
    Spike spikes[MAX_SPIKES];
    long next_puffer;       /* 다음 복어가 나올 틱 */
    int game_over;
    int winner;             /* 2인용: 0 진행 중, 1 P1 승리, 2 P2 승리 */
    long tick;
    int running;
    pthread_mutex_t lock;   /* 여러 스레드가 같이 쓸 때 보호 */
} Game;

/* term.c  (김건호) */
void term_init(void);       /* raw 모드 켜기 + SIGINT 처리 */
void term_restore(void);    /* 원래대로 */
int  read_key(void);        /* 키 없으면 -1 */

/* timer.c (김건호) */
extern volatile sig_atomic_t tick_flag;
void timer_start(int ms);

/* input.c (하유빈) */
void input_start(void);     /* 입력 스레드 시작 (프로그램 시작 시 한 번) */
int  input_get(void);       /* 키 대기열에서 하나 꺼내기, 없으면 -1 */

/* spawner.c (김건호) */
void spawner_start(Game *g);  /* 동물 생성 스레드 시작 */
void spawner_stop(void);      /* 동물 생성 스레드 끝내기 (끝날 때까지 기다림) */

/* hunger.c (김건호) */
void energy_update(Game *g);            /* 매 틱 호출: 에너지 감소, 0이면 game_over */
void energy_eat(Player *p, int amount); /* 먹을 때 호출: amount만큼 에너지 회복 */

/* leaderboard.c (김건호) */
void leaderboard_add(const char *name, int score);
void leaderboard_show(void);

/* settings.c (하유빈) */
#define NAME_MAX_LEN 10                        /* 닉네임 최대 글자 수 */
void settings_load(char *name, int size, int *sound);  /* settings.txt에서 닉네임, 소리 설정 읽기 */
void settings_save(const char *name, int sound);       /* settings.txt에 저장 */

/* sound.c (하유빈) - fork + exec로 paplay 실행 */
enum { SND_EAT, SND_BONUS, SND_LEVELUP, SND_POISON, SND_FREEZE, SND_POP, SND_OVER, SND_COUNT };
void sound_init(void);          /* 시작 시 한 번: WSL이면 Windows 재생기 준비 (pipe) */
void sound_shutdown(void);      /* 종료 시: 배경음악 끄고 재생기 pipe 닫기 */
void sound_play(int id);        /* 효과음 재생 (기다리지 않고 바로 돌아옴) */
void sound_reap(void);          /* 끝난 자식 프로세스 거두기 (매 틱) */
void sound_bgm_start(void);     /* 배경음악 반복 재생 시작 */
void sound_bgm_stop(void);      /* 배경음악 끄기 (SIGTERM) */
void sound_set_enabled(int on); /* 설정: 소리 켜기/끄기 */
int  sound_is_enabled(void);

/* game.c  (하유빈) */
void game_init(Game *g);
void game_setup_players(Game *g, int n);  /* 1인/2인 시작 위치 설정 */
void handle_key(Game *g, int key);
void game_update(Game *g);
int  fish_len(int level);   /* 레벨별 물고기 길이 */
void game_apply_stage(Game *g, const Stage *s);  /* 맵 규칙 적용 (setup_players 다음) */

/* stage.c (하유빈) */
int  stage_load_all(Stage *list, int max);  /* stages 폴더의 .txt 파일 읽기, 개수 반환 */

/* render.c (하유빈) */
void render(const Game *g);
void render_menu(int sel);  /* 메인 메뉴 그리기 (sel: 선택된 항목 0~4) */
void render_stage_menu(const Stage *list, int n, int sel);  /* 맵 선택 화면 */
void render_panel(const char *title, const char *const *lines,
                  const int *swatches, int line_count, int selected,
                  const char *footer1, const char *footer2);


#endif