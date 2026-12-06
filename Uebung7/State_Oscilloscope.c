#include "StateMachine.h"
#include "Adc.h"
#include "Display.h"
#include "Lcd.h"
#include <stm32f072xb.h>
#include <stdbool.h>
#include <stdint.h>

#define SAMPLE_COUNT     48U
#define SAMPLE_DISTANCE  5      // pixels between two samples
#define SAMPLE_PERIOD_MS 100U
#define ADC_MAX          4095
#define CHART_HEIGHT     240
#define CHART_TOP        (LCD_HEIGHT - CHART_HEIGHT)
#define MARKER_SIZE      7

#define ID_START    0
#define ID_CLEAR    1
#define ID_MINIMUM  2
#define ID_MAXIMUM  3

typedef enum {
    PHASE_EMPTY,        // chart is empty
    PHASE_COLLECTING,   // samples are being collected
    PHASE_COMPLETE      // all 48 samples have been collected
} Phase_t;

static Phase_t phase = PHASE_EMPTY;
static uint16_t samples[SAMPLE_COUNT];
static uint8_t sampleCount = 0;

// Set by the timer interrupt, cleared by the state.
static volatile bool sampleEvent = false;


/*******************************************************************************
  Timer (TIM7, period 100 ms). The interrupt only signals the event.
*******************************************************************************/

static void OscTimer_Start(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM7EN;

    TIM7->CR1 = 0;
    TIM7->PSC = (uint16_t)((SystemCoreClock / 1000U) - 1U);  // 1 kHz
    TIM7->ARR = (uint16_t)(SAMPLE_PERIOD_MS - 1U);           // 100 ms
    TIM7->EGR = TIM_EGR_UG;
    TIM7->SR = 0;
    TIM7->DIER = TIM_DIER_UIE;

    sampleEvent = false;
    NVIC_SetPriority(TIM7_IRQn, 2);
    NVIC_EnableIRQ(TIM7_IRQn);
    TIM7->CR1 |= TIM_CR1_CEN;
}

static void OscTimer_Stop(void) {
    TIM7->CR1 &= ~TIM_CR1_CEN;
    TIM7->DIER = 0;
    NVIC_DisableIRQ(TIM7_IRQn);
}

void TIM7_IRQHandler(void) {
    if (TIM7->SR & TIM_SR_UIF) {
        TIM7->SR = ~TIM_SR_UIF;
        sampleEvent = true;
    }
}


/*******************************************************************************
  Chart
*******************************************************************************/

// Fills a rectangle, but only inside the chart area.
static void FillClipped(int x, int y, int w, int h, RGB565_t color) {
    int x1 = x + w;
    int y1 = y + h;

    if (x < 0) x = 0;
    if (y < CHART_TOP) y = CHART_TOP;
    if (x1 > LCD_WIDTH) x1 = LCD_WIDTH;
    if (y1 > LCD_HEIGHT) y1 = LCD_HEIGHT;

    if ((x1 > x) && (y1 > y)) {
        Lcd_FillRectangle((uint_fast16_t)x, (uint_fast16_t)y,
                          (uint_fast16_t)(x1 - x), (uint_fast16_t)(y1 - y), color);
    }
}

// 0 -> bottom of the chart, 4095 (reference voltage) -> top of the chart.
static int SampleToY(uint16_t value) {
    return (LCD_HEIGHT - 1) - (int)(((uint32_t)value * (CHART_HEIGHT - 1)) / ADC_MAX);
}

static void ClearChart(void) {
    Lcd_FillRectangle(0, CHART_TOP, LCD_WIDTH, CHART_HEIGHT, RGB565_BLACK);
}

// Draws the horizontal segment of the sample and the vertical segment
// which connects it to the previous sample.
static void DrawSample(uint8_t index) {
    int x = index * SAMPLE_DISTANCE;
    int y = SampleToY(samples[index]);

    int width = SAMPLE_DISTANCE + 1;
    if (width > LCD_WIDTH - x) {
        width = LCD_WIDTH - x;
    }
    FillClipped(x, y, width, 1, RGB565_GREEN);

    if (index > 0) {
        int yPrev = SampleToY(samples[index - 1]);
        int top = (y < yPrev) ? y : yPrev;
        int bottom = (y < yPrev) ? yPrev : y;
        FillClipped(x, top, 1, bottom - top + 1, RGB565_GREEN);
    }
}

// Returns the index of the smallest / largest sample (the first one if several).
static uint8_t FindExtreme(bool maximum) {
    uint8_t best = 0;
    for (uint8_t i = 1; i < sampleCount; i++) {
        if (maximum ? (samples[i] > samples[best]) : (samples[i] < samples[best])) {
            best = i;
        }
    }
    return best;
}

// Draws a rectangle around the sample.
static void MarkSample(uint8_t index, RGB565_t color) {
    int half = MARKER_SIZE / 2;
    int x = index * SAMPLE_DISTANCE - half;
    int y = SampleToY(samples[index]) - half;

    FillClipped(x, y, MARKER_SIZE, 1, color);
    FillClipped(x, y + MARKER_SIZE - 1, MARKER_SIZE, 1, color);
    FillClipped(x, y, 1, MARKER_SIZE, color);
    FillClipped(x + MARKER_SIZE - 1, y, 1, MARKER_SIZE, color);
}


/*******************************************************************************
  Softkeys
*******************************************************************************/

// Start is enabled unless samples are collected.
// Clear, Minimum and Maximum are only enabled when all samples are there.
static void SetPhase(Phase_t newPhase) {
    phase = newPhase;

    if (phase != PHASE_COLLECTING) {
        Display_EnableSoftkey(ID_START);
    } else {
        Display_DisableSoftkey(ID_START);
    }

    if (phase == PHASE_COMPLETE) {
        Display_EnableSoftkey(ID_CLEAR);
        Display_EnableSoftkey(ID_MINIMUM);
        Display_EnableSoftkey(ID_MAXIMUM);
    } else {
        Display_DisableSoftkey(ID_CLEAR);
        Display_DisableSoftkey(ID_MINIMUM);
        Display_DisableSoftkey(ID_MAXIMUM);
    }
}

static void OnStart(int id) {
    (void)id;
    ClearChart();
    sampleCount = 0;
    SetPhase(PHASE_COLLECTING);
    OscTimer_Start();
}

static void OnClear(int id) {
    (void)id;
    ClearChart();
    sampleCount = 0;
    SetPhase(PHASE_EMPTY);
}

static void OnMinimum(int id) {
    (void)id;
    MarkSample(FindExtreme(false), RGB565_BLUE);
}

static void OnMaximum(int id) {
    (void)id;
    MarkSample(FindExtreme(true), RGB565_RED);
}


/*******************************************************************************
  State
*******************************************************************************/

static void TakeSample(void) {
    uint16_t value = 0;

    if (Adc_Read(ADC_CHANNEL_POTENTIOMETER, &value)) {
        return;  // Conversion failed: skip this sample, try again at next event.
    }

    samples[sampleCount] = value;
    DrawSample(sampleCount);
    sampleCount++;

    if (sampleCount >= SAMPLE_COUNT) {
        OscTimer_Stop();
        SetPhase(PHASE_COMPLETE);
    }
}

static void Enter(void) {
    sampleCount = 0;
    Lcd_FillRectangle(0, 0, LCD_WIDTH, LCD_HEIGHT, RGB565_BLACK);

    Display_SetSoftkey(ID_START,   8,  6, 108, 30, "Start",   OnStart);
    Display_SetSoftkey(ID_CLEAR,   124, 6, 108, 30, "Clear",   OnClear);
    Display_SetSoftkey(ID_MINIMUM, 8,  44, 108, 30, "Minimum", OnMinimum);
    Display_SetSoftkey(ID_MAXIMUM, 124, 44, 108, 30, "Maximum", OnMaximum);

    SetPhase(PHASE_EMPTY);
}

static State_t const * Process(void) {
    Display_CheckSoftkeys();

    if (sampleEvent) {
        sampleEvent = false;
        if (phase == PHASE_COLLECTING) {
            TakeSample();
        }
    }

    return &State_Oscilloscope;
}

static void Exit(void) {
    OscTimer_Stop();
    Lcd_FillRectangle(0, 0, LCD_WIDTH, LCD_HEIGHT, RGB565_BLACK);
}

State_t const State_Oscilloscope = { Enter, Process, Exit };
