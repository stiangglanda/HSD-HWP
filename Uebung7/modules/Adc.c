// Include module header files.
#include "Adc.h"
#include "Gpio.h"

// Include toolchain header files.
#include <stm32f072xb.h>

// Include C standard library header files.
#include <stddef.h>

// Maximum number of loop passes while waiting for a hardware flag.
// One pass takes a few CPU cycles, so this is far longer than any
// calibration, enable or conversion (about 21 us), but still finite.
#define ADC_TIMEOUT_LOOPS 100000UL


/*******************************************************************************
  Private
*******************************************************************************/

static int Adc_IsValidChannel(Adc_Channel_t channel)
{
  switch(channel)
  {
    case ADC_CHANNEL_POTENTIOMETER:
    case ADC_CHANNEL_TEMPERATURE:
    case ADC_CHANNEL_VREFINT:
      return 1;
    default:
      return 0;
  }
}

// Stops a running conversion and disables the ADC (needed before calibration).
static int Adc_StopAndDisable(void)
{
  uint32_t timeout;

  // Stop any ongoing conversion.
  if(ADC1->CR & ADC_CR_ADSTART)
  {
    ADC1->CR |= ADC_CR_ADSTP;
    timeout = ADC_TIMEOUT_LOOPS;
    while(ADC1->CR & ADC_CR_ADSTP)
    {
      if(timeout-- == 0)
      {
        return ADC_ERROR_STOP_TIMEOUT;
      }
    }
  }

  // Disable the ADC.
  if(ADC1->CR & ADC_CR_ADEN)
  {
    ADC1->CR |= ADC_CR_ADDIS;
    timeout = ADC_TIMEOUT_LOOPS;
    while(ADC1->CR & ADC_CR_ADEN)
    {
      if(timeout-- == 0)
      {
        return ADC_ERROR_DISABLE_TIMEOUT;
      }
    }
  }

  return ADC_ERROR_NONE;
}


/*******************************************************************************
  Public
*******************************************************************************/

int Adc_Initialize(void)
{
  // Potentiometer pin PC4 in analog mode.
  if(Gpio_Initialize(GPIO_ID_POTENTIOMETER, GPIO_MODE_INPUT_ANALOG, false))
  {
    return ADC_ERROR_GPIO_INIT;
  }

  // Enable peripheral clock and reset peripheral registers.
  RCC->APB2ENR |= RCC_APB2ENR_ADCEN;
  RCC->APB2RSTR |= RCC_APB2RSTR_ADCRST;
  RCC->APB2RSTR &= ~RCC_APB2RSTR_ADCRST;

  // Disable all interrupts and clear all flags (write 1 to clear).
  ADC1->IER = 0;
  ADC1->ISR = ADC_ISR_AWD | ADC_ISR_OVR | ADC_ISR_EOSEQ
            | ADC_ISR_EOC | ADC_ISR_EOSMP | ADC_ISR_ADRDY;

  // Configuration register 1:
  // 12-bit resolution (RES = 00), right alignment (ALIGN = 0),
  // software trigger (EXTEN = 00), single conversion (CONT = 0).
  ADC1->CFGR1 &= ~( ADC_CFGR1_RES_Msk
                  | ADC_CFGR1_ALIGN_Msk
                  | ADC_CFGR1_EXTEN_Msk
                  | ADC_CFGR1_CONT_Msk
                  | ADC_CFGR1_DISCEN_Msk
                  | ADC_CFGR1_DMAEN_Msk );

  // Configuration register 2: ADC clock = PCLK / 4.
  ADC1->CFGR2 = (ADC1->CFGR2 & ~ADC_CFGR2_CKMODE_Msk) | ADC_CFGR2_CKMODE_1;

  // Sampling time: 239.5 ADC clock cycles (SMP = 111).
  ADC1->SMPR = (ADC1->SMPR & ~ADC_SMPR_SMP_Msk) | ADC_SMPR_SMP_Msk;

  // Enable temperature sensor and internal reference.
  ADC->CCR |= ADC_CCR_TSEN | ADC_CCR_VREFEN;

  return ADC_ERROR_NONE;
}

int Adc_Calibrate(void)
{
  uint32_t timeout;

  // Calibration is only allowed while the ADC is disabled.
  int error = Adc_StopAndDisable();
  if(error)
  {
    return error;
  }

  // Start calibration and wait until it is done.
  ADC1->CR |= ADC_CR_ADCAL;
  timeout = ADC_TIMEOUT_LOOPS;
  while(ADC1->CR & ADC_CR_ADCAL)
  {
    if(timeout-- == 0)
    {
      return ADC_ERROR_CALIBRATION_TIMEOUT;
    }
  }

  // Enable the ADC: clear ADRDY (write 1), set ADEN, wait for ADRDY.
  ADC1->ISR = ADC_ISR_ADRDY;
  ADC1->CR |= ADC_CR_ADEN;
  timeout = ADC_TIMEOUT_LOOPS;
  while(!(ADC1->ISR & ADC_ISR_ADRDY))
  {
    if(timeout-- == 0)
    {
      return ADC_ERROR_ENABLE_TIMEOUT;
    }
  }

  return ADC_ERROR_NONE;
}

int Adc_Read(Adc_Channel_t channel, uint16_t * value)
{
  if(value == NULL)
  {
    return ADC_ERROR_NULL_POINTER;
  }
  if(!Adc_IsValidChannel(channel))
  {
    return ADC_ERROR_INVALID_CHANNEL;
  }
  if(!(ADC1->CR & ADC_CR_ADEN))
  {
    return ADC_ERROR_NOT_ENABLED;
  }

  // Select exactly one channel.
  ADC1->CHSELR = (1UL << (uint32_t)channel);

  // Start conversion and wait for end of conversion.
  ADC1->CR |= ADC_CR_ADSTART;
  uint32_t timeout = ADC_TIMEOUT_LOOPS;
  while(!(ADC1->ISR & ADC_ISR_EOC))
  {
    if(timeout-- == 0)
    {
      // Abort the conversion so the ADC stays usable.
      ADC1->CR |= ADC_CR_ADSTP;
      return ADC_ERROR_CONVERSION_TIMEOUT;
    }
  }

  // Reading DR also clears the EOC flag.
  *value = (uint16_t)(ADC1->DR & 0x0FFF);

  return ADC_ERROR_NONE;
}