#include "stm32l4xx_hal.h"

#define NUM_VOICES 2
#define NOTES 14
#define VOICE_MAX 20000

#define STEP_MS 150
#define STEPS 28
#define DRUM_MAX 20000

#define KICK 1
#define SNARE 2
#define HAT 3

#define STEP_OF(hz) ((uint32_t)(((uint64_t)(hz) << 32) / 48000))
#define KICK_START STEP_OF(150)
#define KICK_END STEP_OF(45)
#define KICK_DROP 1960

typedef struct
{
    uint32_t phase;
    volatile uint32_t step;
    uint16_t volume;
    uint8_t attacking;
    volatile uint8_t noteCount;
    uint8_t lastNoteCount;
} Voice;

Voice voices[NUM_VOICES];

uint16_t song[NUM_VOICES][NOTES] = 
{
    {262,262,392,392,440,
        440,392, 349,349,330,330,294,294,262},
    {131,131,131,131,175,175,
        131, 175,175,131,131,196,196,131}
};

typedef struct
{
    uint32_t phase;
    uint32_t step;
    uint16_t volume;
    uint8_t kind;
    uint8_t holdCount;
    int32_t held;
    uint32_t rng;
    uint8_t lastDrumCount;
} Drum;

Drum drum = { .rng = 2463534242u};

volatile uint8_t drumType = 0;
volatile uint8_t drumCount = 0;

uint8_t drums[STEPS] = 
{
    KICK,HAT,SNARE,HAT, KICK,HAT,SNARE,HAT,
    KICK,HAT,SNARE,HAT, KICK,HAT,SNARE,HAT,
    KICK,HAT,SNARE,HAT, KICK,HAT,SNARE,HAT,
    KICK,HAT,SNARE,HAT
};


UART_HandleTypeDef huart2;
TIM_HandleTypeDef  htim2;

volatile uint8_t buf[256];
volatile uint8_t head = 0;
volatile uint8_t tail = 0;

//the chip is too slow for the very high sounding music 
//(4MHz) so im trying to upgrade that artificially
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    osc.OscillatorType = RCC_OSCILLATORTYPE_MSI;
    osc.MSIState = RCC_MSI_ON;
    osc.MSIClockRange = RCC_MSIRANGE_6;
    osc.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_MSI;
    osc.PLL.PLLM = 1;
    osc.PLL.PLLN = 40;
    osc.PLL.PLLR = 2;
    osc.PLL.PLLP = 7;
    osc.PLL.PLLQ = 4;
    HAL_RCC_OscConfig(&osc);

    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_4);
}

uint32_t note_step(uint32_t freq)
{
    return (uint32_t)(((uint64_t)freq << 32) / 48000);
}

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_TIM2_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_2;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart2.Instance = USART2;
    huart2.Init.BaudRate = 921600;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&huart2);

    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 0;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 1666;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_Base_Init(&htim2);

    HAL_NVIC_SetPriority(TIM2_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    HAL_TIM_Base_Start_IT(&htim2);

    uint32_t lastChange = 0;
    uint8_t stepIndex = 0;

    while (1)
    {
        if (HAL_GetTick() - lastChange >= STEP_MS)
        {
            lastChange = HAL_GetTick();

            if ((stepIndex & 1) == 0)
            {
                for (uint8_t v = 0; v < NUM_VOICES; v++)
                {
                    voices[v].step = note_step(song[v][stepIndex / 2]);
                    voices[v].noteCount++;
                }
            }

            if(drums[stepIndex] != 0)
            {
                drumType = drums[stepIndex];
                drumCount++;
            }

            stepIndex++;
            if (stepIndex >= STEPS)
            {
                stepIndex = 0;
            }
        }


    uint8_t chunk[64];
    uint8_t n = 0;

        while (tail != head && n < 64)
        {
            chunk[n] = buf[tail];
            n++;
            tail++;
        }

        if (n > 0)
        {
            HAL_UART_Transmit(&huart2, chunk, n, 100);
        }

    }
}

    void TIM2_IRQHandler(void)
    {
        HAL_TIM_IRQHandler(&htim2);
    }

    void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
    {
        if (htim->Instance == TIM2)
        {
            int32_t mix = 0;

            for (uint8_t v = 0; v < NUM_VOICES; v++)
            {
                Voice *vc = &voices[v];

                if (vc->noteCount != vc -> lastNoteCount)
                {
                    vc->lastNoteCount = vc->noteCount;
                    vc->attacking = 1;
                }

                if (vc->attacking)
                {
                    if (vc->volume < VOICE_MAX - 70)
                    {
                        vc->volume += 70;
                    } else {
                        vc->volume = VOICE_MAX;
                        vc->attacking = 0;
                    } 
                }
                else if (vc->volume >1)
                {
                    vc->volume -= 1;
                }
                else
                {
                    vc->volume = 0;
                }

                vc->phase += vc->step;

                uint32_t p = vc->phase >> 16;
                int32_t wave;
                if (p < 32768)
                {
                    wave = (int32_t)p * 2 - 32767;
                } else {
                    wave = 98303 - (int32_t)p * 2;
                }

                mix += (wave * (int32_t)(vc->volume >> 8)) >> 16;

                }

                if (drumCount != drum.lastDrumCount)
                {
                    drum.lastDrumCount = drumCount;
                    drum.kind = drumType;
                    drum.volume = DRUM_MAX;
                    drum.phase = 0;
                    drum.step = KICK_START;
                }

                if (drum.kind != 0)
                {
                    uint16_t decay;
                    if (drum.kind == KICK)
                    {
                        decay = 2;
                    } else if (drum.kind == SNARE)
                    {
                        decay = 3;
                    } else {
                        decay = 14;
                    }

                    if (drum.volume > decay)
                    {
                        drum.volume -= decay;
                    } else {
                        drum.volume = 0;
                        drum.kind = 0;
                    }
                }

                int32_t dwave = 0;

                if (drum.kind == KICK)
                {
                    if (drum.step > KICK_END + KICK_DROP)
                    {
                        drum.step -= KICK_DROP;
                    }
                    drum.phase += drum.step;
                        
                    uint32_t dp = drum.phase >> 16;
                    if (dp < 32768)
                    {
                        dwave = (int32_t)dp * 2 - 32767;
                    } else {
                        dwave = 98303 - (int32_t)dp * 2;
                    }
                } else if (drum.kind == SNARE || drum.kind == HAT)
                {
                    if (drum.holdCount == 0)
                    {
                        drum.rng ^= drum.rng << 13;
                        drum.rng ^= drum.rng >> 17;
                        drum.rng ^= drum.rng << 5;
                        drum.held = (int32_t)(drum.rng >> 16) - 32768;
                        drum.holdCount = (drum.kind == SNARE) ? 3 : 1;
                    }
                    drum.holdCount--;
                    dwave = drum.held;
                }

                mix += (dwave * (int32_t)(drum.volume >> 8)) >> 16;
                

                if (mix > 127)
                {
                    mix = 127;
                }
                if (mix < -128)
                {
                    mix = -128;
                }

                buf[head] = (uint8_t)(128 + mix);
                head++;

            }
    }


    void SysTick_Handler(void)
    {
        HAL_IncTick();
    }