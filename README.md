# Eat or Be Eaten 🐟

A real-time terminal food-chain game in C. Eat smaller fish, grow, and avoid bigger ones.
Built without ncurses: raw terminal control (termios), SIGALRM game ticks, 3 POSIX threads, and fork/exec-based sound processes.

터미널에서 플레이하는 먹이사슬 생존 게임입니다. 먹이와 작은 물고기를 먹어 점수와 레벨을 올리고, 더 강한 물고기와 복어의 공격을 피해 오래 살아남으세요.

- 혼자 기록에 도전하는 **싱글 플레이**와 한 키보드로 겨루는 **2인 대전**
- 서로 다른 규칙과 배경색을 가진 **3가지 바다 맵**
- 점수에 따른 성장, 시간에 따른 적 난이도 상승, 복어의 시간차 공격
- C의 스레드·시그널·프로세스·파일 I/O를 사용한 터미널 게임

- **과목**: ELEC462 System Programming (경북대학교)
- **팀**: 12조 · 팀 물고기
- **팀원**: 김건호, 하유빈

## 스크린샷

| 메인 메뉴 | 맵 선택 |
| --- | --- |
| ![메인 메뉴](docs/menu.png) | ![맵 선택](docs/stage.png) |

| 싱글 플레이 (얕은 바다) | 복어 폭발과 게임 오버 |
| --- | --- |
| ![게임 화면](docs/play.png) | ![게임 오버](docs/gameover.png) |

| 2인 대전 (오염된 바다) | 2인 대전 (얼음 바다) |
| --- | --- |
| ![2인 대전 오염된 바다](docs/battle_polluted.png) | ![2인 대전 얼음 바다](docs/battle_ice.png) |

---

## 빌드와 실행

### 필요한 환경

- Ubuntu 24.04 또는 WSL의 Ubuntu
- GCC와 GNU Make (`build-essential` 패키지)
- ANSI 이스케이프 코드를 지원하는 터미널
- 사운드 재생은 선택 사항: `paplay` (`pulseaudio-utils` 패키지)

게임 빌드와 실행에는 별도의 외부 라이브러리가 필요하지 않습니다. 사운드 재생 프로그램이 없더라도 게임은 실행되지만, 효과음과 배경음악은 들리지 않습니다.

Ubuntu에서는 다음과 같이 준비할 수 있습니다.

```bash
sudo apt update
sudo apt install build-essential
# 사운드를 사용하려는 경우에만 설치
sudo apt install pulseaudio-utils
```

### 실행

```bash
make
./eat
```

- 프로젝트 폴더에서 실행해야 합니다. 맵과 사운드 파일 경로가 현재 작업 폴더 기준으로 지정되어 있습니다.
- 터미널 창은 **가로 80칸, 세로 24줄 이상**이어야 화면이 잘리지 않습니다.
- 빌드 결과물 삭제: `make clean` (`eat` 실행 파일만 삭제합니다.)
- 닉네임·사운드 설정은 `settings.txt`, 싱글 플레이 기록은 `leaderboard.dat`에 저장됩니다. 두 파일은 실행한 폴더에 만들어지며, 다음 실행에도 유지됩니다.

---

## 조작 방법

| 키                  | 동작                                                         |
| ------------------- | ------------------------------------------------------------ |
| `W` `A` `S` `D`     | P1 이동 (1인용에서는 방향키도 사용 가능)                     |
| 방향키              | P2 이동 (2인용)                                              |
| `Q`                 | 메인 메뉴: 종료 / 게임 중: 메뉴로 돌아가기 / 다른 화면: 뒤로 |
| `Enter` 또는 숫자키 | 메뉴 선택                                                    |
| `Ctrl+C`            | 강제 종료 (터미널 설정은 자동으로 복구됨)                    |

키를 한 번 누르면 그 방향으로 몇 칸 헤엄친 뒤 멈춥니다 (가로 5칸, 세로 2칸).

---

## 게임 규칙

### 먹이

| 기호 | 효과                                |
| ---- | ----------------------------------- |
| `*`  | +1점                                |
| `@`  | +3점, 3초 동안 속도 2배             |
| `x`  | -2점 (오염된 바다)                  |
| `F`  | 2초 동안 모든 적이 멈춤 (얼음 바다) |

### 성장

점수가 **10 / 25 / 50점**이 되면 레벨이 오르고 몸이 길어집니다.

```
Lv1 ><>   Lv2 ><o>   Lv3 ><))o>   Lv4 ><((((o>
```

### 에너지

- 에너지는 1초마다 `현재 레벨`만큼 줄어듭니다. 레벨이 높을수록 빨리 배고파집니다.
- 먹이(+10), `@`(+20), 작은 물고기(+15), `F`(+10)를 먹으면 다시 찹니다 (최대 100).
- **에너지가 0이 되면** 게임이 끝납니다. 25% 아래로 떨어지면 에너지 바가 빨간색이 됩니다.

### 적 물고기

- 화면 양쪽에서 등장합니다. 게임 시간이 지날수록 등장 가능한 최대 레벨과 동시에 존재할 수 있는 수가 늘고, 이동 속도도 빨라집니다.
- **나보다 레벨이 낮으면** 잡아먹고 `레벨 × 2`점을 얻습니다.
- **같거나 높으면** 부활 없이 게임이 끝납니다.

| 게임 경과 시간 | 적의 최대 레벨 | 동시에 존재할 수 있는 최대 수 |
| -------------- | -------------- | ----------------------------- |
| 0~29초         | Lv1            | 15마리                        |
| 30~59초        | Lv2            | 20마리                        |
| 60~89초        | Lv3            | 30마리                        |
| 90초 이후      | Lv4            | 40마리                        |

새 적은 약 0.6초마다 생성됩니다. 생성할 때 같은 줄의 다른 물고기와 간격을 확보할 수 있는 위치를 찾습니다.

### 복어 🐡

- 게임 시작 10초 뒤부터 맵 안에 나타나 시간이 지나면 부풀다가 터집니다.

  | 시간  | 모양                                                         |
  | ----- | ------------------------------------------------------------ |
  | 0~3초 | `(o)`                                                        |
  | 3~5초 | `(O)` 노랑                                                   |
  | 5~6초 | `(@)` 빨강 깜빡임                                            |
  | 6초   | 터지면서 가시 `-` `\|` `/` `\` 를 8방향으로 화면 끝까지 발사 |

- 복어 몸이나 가시에 닿으면 게임이 끝납니다.
- **가장 높은 플레이어 레벨**과 **지난 시간** 중 더 높은 기준으로 단계가 올라가며, 한 번에 나오는 복어가 늘어납니다.

  | 단계 | 조건                | 한 번에 | 간격 |
  | ---- | ------------------- | ------- | ---- |
  | 1    | Lv1                 | 1마리   | 20초 |
  | 2    | Lv2 또는 60초       | 2마리   | 15초 |
  | 3    | Lv3 이상 또는 120초 | 3마리   | 10초 |

### 2인 대전

- 한 키보드로 두 명이 플레이합니다 (P1 파랑, P2 빨강).
- 플레이어끼리 부딪히면 **레벨이 높은 쪽**이 승리, 레벨이 같으면 **점수가 높은 쪽**이 승리합니다.
- 한 명이 적·복어에게 당하거나 에너지가 0이 되면 상대가 승리합니다. 둘이 동시에 에너지가 0이 되면 무승부(DRAW)입니다.

### 맵

| 맵                         | 특징                                              |
| -------------------------- | ------------------------------------------------- |
| Shallow Sea (얕은 바다)    | 기본 규칙                                         |
| Polluted Sea (오염된 바다) | 독 먹이 `x`, 지나갈 수 없는 쓰레기 벽 `#`         |
| Ice Sea (얼음 바다)        | 적이 가끔 미끄러지듯 빠르게 이동, 얼음 아이템 `F` |

맵은 `stages/` 폴더의 `.txt` 파일에서 읽어옵니다.

```
# stages/3_ice.txt
name=Ice Sea
bg=254        # 배경색 (256색 번호)
feature=2     # 0 기본, 1 오염된 바다, 2 얼음 바다
```

`name`은 메뉴와 화면에 표시할 이름, `bg`는 터미널의 256색 배경 번호(0은 배경색 없음), `feature`는 맵 규칙입니다. 맵 규칙은 `0` 기본, `1` 오염된 바다, `2` 얼음 바다입니다. `#`으로 시작하는 줄은 주석입니다. 맵 파일을 찾지 못하면 기본 바다로 시작합니다.

### 메뉴

`1. Single Play` · `2. 2P Battle` · `3. Leaderboard` · `4. Settings` · `5. Quit`

싱글 또는 2인 모드를 고른 다음 맵을 선택하면 게임이 시작됩니다. 게임 중 `Q`를 누르면 메인 메뉴로 돌아갑니다. 게임 오버 화면에서는 `Q`로 나갈 수 있습니다.

### 리더보드와 닉네임

- `4. Settings`에서 닉네임(영문·숫자·`_`, 최대 10자)을 정할 수 있고, `settings.txt`에 저장되어 다시 실행해도 유지됩니다.
- 1인용 게임이 끝나면 그 닉네임으로 점수가 `leaderboard.dat`에 저장되고, 메뉴에서 상위 10명을 볼 수 있습니다.
- 2인 대전 점수는 개인 기록에 추가하지 않습니다.

### 사운드 🔊

게임 중에는 배경음악이 반복되고, 상황마다 효과음이 납니다. `4. Settings`의 `Sound`로 켜고 끌 수 있습니다 (`settings.txt`에 저장).
소리를 들으려면 `sudo apt install pulseaudio-utils`가 필요합니다 (없어도 게임은 정상 실행).

| 상황                 | 소리                          | 파일          |
| -------------------- | ----------------------------- | ------------- |
| 먹이 `*`             | 짧은 "띡"                     | `eat.wav`     |
| `@`, 물고기 잡아먹기 | "띠링"                        | `bonus.wav`   |
| 레벨업               | 올라가는 음 4개               | `levelup.wav` |
| 독 먹이 `x`          | 낮은 "뿌우"                   | `poison.wav`  |
| 얼음 아이템 `F`      | 반짝이는 소리                 | `freeze.wav`  |
| 복어 터짐            | "퍽"                          | `pop.wav`     |
| 게임 오버            | 내려가는 음 (배경음악은 멈춤) | `over.wav`    |

- 소리 파일은 `tools/make_sounds.py`로 직접 합성했습니다 (외부 음원 없음).
- 이미 효과음 3개가 재생 중이면 새 효과음은 건너뜁니다.

---

## 사용한 시스템 프로그래밍 기술

| 기능                                  | 시스템 콜 / 라이브러리                                                    | 파일                  |
| ------------------------------------- | ------------------------------------------------------------------------- | --------------------- |
| 키 입력을 Enter 없이 바로 읽기        | `tcgetattr`, `tcsetattr`, `read`                                          | `term.c`              |
| 게임 속도 (0.05초 틱)                 | `setitimer`, `sigaction(SIGALRM)`, `pause`                                | `timer.c`, `main.c`   |
| Ctrl+C 시 터미널 복구                 | `sigaction(SIGINT)`, `_exit`                                              | `term.c`              |
| 화면 출력                             | `write` + ANSI escape code (ncurses 미사용)                               | `render.c`            |
| 키 입력 스레드 + 키 대기열            | `pthread_create`, `pthread_mutex_lock` / `unlock`                         | `input.c`             |
| 적 물고기 생성 스레드                 | `pthread_create`, `pthread_join`                                          | `spawner.c`           |
| 타이머 시그널을 메인 스레드로만       | `pthread_sigmask`                                                         | `main.c`              |
| 스레드 간 게임 데이터 보호            | `pthread_mutex_lock` / `unlock`                                           | `main.c`, `spawner.c` |
| 리더보드 저장                         | `open`, `read`, `write`, `lseek`, `close`                                 | `leaderboard.c`       |
| 닉네임·사운드 설정 저장               | `open`, `read`, `write`, `close`                                          | `settings.c`          |
| 맵 목록 읽기                          | `opendir`, `readdir`, `closedir`, `stat`                                  | `stage.c`             |
| 효과음 재생 (외부 프로그램 실행)      | `fork`, `execlp`, `open`, `dup2`, `close`, `_exit`                        | `sound.c`             |
| 끝난 효과음 프로세스 정리 (좀비 방지) | `waitpid(WNOHANG)`                                                        | `sound.c`, `main.c`   |
| 배경음악 반복과 종료                  | `fork`, `kill(SIGTERM)`, `sigaction`, `sigprocmask`, `waitpid`, `getppid` | `sound.c`             |
| WSL 효과음 지연 개선 (Windows 재생기에 소리 이름 전달) | `pipe`, `fcntl`, `getcwd`, `fork`, `execlp`, `write` | `sound.c` |

### 구조

#### 프로그램 실행 흐름

프로그램은 메뉴와 게임을 반복하며, 한 판이 끝날 때마다 Spawner 스레드와 게임 mutex를 정리한 뒤 메뉴로 돌아갑니다.

```mermaid
flowchart TD
    Start["시작: 맵·설정 읽기, 터미널 준비<br/>입력 스레드·타이머 시작"] --> Menu{"메인 메뉴"}
    Menu -->|"싱글 / 2인 선택"| Stage["맵 선택"]
    Stage -->|"Q: 메뉴로"| Menu
    Stage --> Init["게임·플레이어·맵 초기화<br/>게임 mutex 생성"]
    Init --> Run["Spawner 시작<br/>설정에 따라 배경음악 재생"]
    Run --> Tick["틱마다 입력 처리<br/>game_update → render"]
    Tick --> QuitGame{"게임 중 또는 종료 화면에서 Q?"}
    QuitGame -->|아니오| Tick
    QuitGame -->|예| Cleanup["Spawner 종료 대기<br/>mutex·배경음악 정리"]
    Cleanup --> Solo{"싱글 플레이?"}
    Solo -->|예| Save["점수를 리더보드에 저장"]
    Solo -->|아니오| Menu
    Save --> Menu
    Menu -->|"리더보드 / 설정"| Other["선택한 화면 처리"]
    Other --> Menu
    Menu -->|종료 선택| Exit["터미널 설정 복구 후 종료"]
```

#### 스레드·프로세스 간 동작

```mermaid
flowchart LR
    I["입력 스레드<br/>read()로 키를 읽어 대기열에 넣음"] -->|"키 대기열 (mutex)"| M["메인 스레드<br/>pause() → SIGALRM<br/>키 처리 → game_update<br/>render → write()"]
    M <-->|"게임 mutex"| S["Spawner 스레드<br/>0.6초마다 적 물고기 생성<br/>g->animals에 추가"]
    M -->|"sound_bgm_start(): fork()"| B["배경음악 관리 프로세스"]
    B -->|"fork() → exec()"| P["paplay<br/>sounds/bgm.wav"]
    P -->|"곡 종료 후 waitpid, 반복"| B
    M -->|"sound_bgm_stop(): SIGTERM"| B
    B -->|"재생 중인 paplay에 SIGTERM"| P
    M -->|"효과음 sound_play(): fork() → exec()"| FX["paplay 효과음<br/>동시 최대 3개"]
    M -.->|"매 틱 회수<br/>waitpid(WNOHANG)"| FX
```

- **입력 스레드**는 키보드만 보고, 들어온 키를 원형 버퍼(대기열)에 넣습니다. 메뉴, 맵 선택, 게임, 리더보드 화면 모두 이 대기열에서 키를 꺼내 씁니다. 대기열은 두 스레드가 같이 쓰므로 별도의 mutex로 보호합니다.
- **Spawner 스레드**와 메인 스레드는 같은 `animals` 배열을 쓰기 때문에 게임 mutex로 보호합니다.
- 스레드를 만들기 전에 메인에서 `SIGALRM`을 막고(`pthread_sigmask`), 만든 뒤에 메인만 다시 풉니다. 새 스레드는 막힌 상태를 물려받으므로, 타이머 시그널은 항상 메인 스레드의 `pause()`를 깨웁니다.
- 게임이 끝나면 `pthread_join`으로 Spawner 스레드가 완전히 끝난 뒤에 mutex를 제거합니다.
- **배경음악은 스레드가 아니라 프로세스**로 재생합니다. 메인에서 `fork()`한 관리 프로세스가 다시 `fork()`와 `exec()`로 `paplay`를 실행하고, 한 곡이 끝나면 다시 실행해 반복합니다. 종료할 때 메인이 `SIGTERM`을 보내면 관리 프로세스가 재생 중인 `paplay`도 종료시킵니다.
- **효과음**도 `fork()`와 `exec()`로 별도 `paplay` 프로세스에서 재생합니다. 메인은 매 틱 `waitpid(WNOHANG)`으로 끝난 자식 프로세스를 기다리지 않고 회수합니다.
- **ncurses를 쓰지 않은 이유**: ncurses는 여러 스레드에서 동시에 쓰기에 안전하지 않아서, `termios`와 `write`로 터미널을 직접 제어했습니다.

---

## 만들면서 겪은 문제와 해결

| 문제 | 원인 | 해결 |
| --- | --- | --- |
| 2인 대전에서 먼저 누르고 있던 사람의 입력이 끊김 | 터미널은 키를 뗀 순간을 알려주지 않고, 꾹 누르면 마지막 키만 반복됨 | 키 한 번에 몇 칸 헤엄치는 조작으로 변경, 입력 스레드가 두 사람의 키를 대기열에 모음 |
| 위아래 이동이 좌우보다 훨씬 빨라 보임 | 터미널 칸이 세로로 김 | 가로는 2틱, 세로는 4틱마다 한 칸 이동 |
| 게임이 가끔 멈춤 | `SIGALRM`이 메인이 아닌 다른 스레드로 전달되어 `pause()`가 깨어나지 못함 | 스레드 생성 전 `pthread_sigmask`로 막고 메인만 다시 풂 |
| 게임 종료 시 충돌 | Spawner가 아직 mutex를 쓰는 중에 mutex를 제거 | `pthread_join`으로 스레드 종료를 기다린 뒤 mutex 제거 |
| 스레드가 있는 상태에서 `fork` | 자식에는 `fork`를 부른 스레드 하나만 복사되고, 잠긴 mutex가 넘어올 수 있음 | 자식은 곧바로 `exec`, `dup2`로 출력을 `/dev/null`로 돌리고, `waitpid`로 좀비 회수 |
| WSL에서 효과음이 0.2~0.5초 늦게 들림 | `time`으로 측정하니 프로그램은 0.02초, 지연은 WSL → Windows 오디오 경로에서 발생 | WSL에서는 Windows 재생기를 미리 띄워 두고 `pipe`로 소리 이름만 전달 |

---

## 파일 구조

```
eat-or-be-eaten/
├── Makefile
├── README.md
├── docs/                README 스크린샷
├── include/
│   └── game.h           공용 구조체와 함수 선언
├── sounds/              배경음악과 효과음
│   ├── bgm.wav
│   ├── bonus.wav
│   ├── eat.wav
│   ├── freeze.wav
│   ├── levelup.wav
│   ├── over.wav
│   ├── poison.wav
│   └── pop.wav
├── stages/              맵 설정 파일
│   ├── 1_shallow.txt
│   ├── 2_polluted.txt
│   └── 3_ice.txt
├── src/                 게임 구현
│   ├── main.c           메뉴와 게임 흐름
│   ├── game.c           이동, 충돌, 점수, 맵 규칙, 복어
│   ├── render.c         화면, 메뉴 그리기
│   ├── stage.c          stages 폴더 읽기
│   ├── settings.c       닉네임·사운드 설정 저장과 불러오기
│   ├── sound.c          효과음, 배경음악 (fork/exec)
│   ├── input.c          입력 스레드, 키 대기열
│   ├── term.c           터미널 raw 모드, 키 입력
│   ├── timer.c          SIGALRM 타이머
│   ├── spawner.c        적 생성 스레드, 난이도
│   ├── hunger.c         에너지 감소와 회복
│   └── leaderboard.c    점수 저장과 순위
├── tools/
│   └── make_sounds.py  사운드 파일 생성 스크립트
├── eat                 make로 생성되는 실행 파일
├── settings.txt        실행 중 생성되는 설정 파일
└── leaderboard.dat     실행 중 생성되는 점수 파일
```

`eat`, `settings.txt`, `leaderboard.dat`은 실행 폴더에 생성되는 파일입니다. `make clean`은 실행 파일 `eat`만 삭제하며, 저장된 설정과 점수는 그대로 둡니다.