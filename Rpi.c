#include <stdio.h>
#include <wiringPi.h>
#include <sys/time.h> 

#define SYNC_PIN 21 

volatile long long time_offset = 0;
volatile int sync_flag_for_main = 0;

// Absolute time : 현재 시간 (ms)
long long current_timestamp_ms() {
    struct timeval te;
    gettimeofday(&te, NULL);
    long long milliseconds = te.tv_sec * 1000LL + te.tv_usec / 1000;
    return milliseconds;
}

// 신호감지 및 기준점 설정, gpio가 들어오면 무조건 리셋하는 인터럽트
void signal_callback(void) {
    // 1. 절대 시간을 가져옴
    long long now = current_timestamp_ms();

    // 2. 신호가 들어온 시간을 기준점으로 삼음
    time_offset = now;

    // 3. 메인 루프에 "리셋됐어!"라고 알림
    sync_flag_for_main = 1;
}

// relative time (오프셋만 뺀 순수 시간)
long long get_logical_time_ms() {
    return current_timestamp_ms() - time_offset;
}

int main(void) {
    if (wiringPiSetupGpio() == -1) return 1;

    pinMode(SYNC_PIN, INPUT);
    pullUpDnControl(SYNC_PIN, PUD_UP);

    if (wiringPiISR(SYNC_PIN, INT_EDGE_FALLING, &signal_callback) < 0) return 1;

    printf("Slave System Ready (Always Sync Mode).\n");
    printf("Waiting for STM32 Reset Signal...\n\n");

    long long last_print_time = 0;

    /* tmtest.c 의 main 함수 while 루프 내부 */

    while (1) {
        // [1] 리셋 신호 감지 시 (이 부분이 중요합니다!)
        if (sync_flag_for_main) {
            printf("\n>>> [SYNC] Timer Reset by STM32! (T=0) <<<\n");

            // [수정 포인트] 리셋된 즉시 0ms를 강제로 한 번 찍어줍니다.
            // 이렇게 해야 눈으로 "아, 지금 0이구나"라고 확인이 됩니다.
            printf("R-Pi Time: 0 ms\n");

            // [핵심] 다음 출력이 정확히 1000ms 뒤에 찍히도록 기준점을 0으로 재설정
            last_print_time = 0;

            sync_flag_for_main = 0;
        }

        // [2] 평소 시간 출력
        long long current_ms = get_logical_time_ms();

        // 리셋 시점부터 1초마다 출력
        if (current_ms - last_print_time >= 1000) {
            printf("R-Pi Time: %lld ms\n", current_ms);

            // 오차가 누적되지 않도록 현재 시간이 아니라 '목표 시간' 기준으로 갱신
            // (1000, 2000, 3000... 딱 떨어지게 만듦)
            last_print_time += 1000;
        }

        delay(1);
    }
    return 0;
}