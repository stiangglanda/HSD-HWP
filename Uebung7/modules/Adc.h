#ifndef ADC_H
#define ADC_H

#include <stdint.h>

/*******************************************************************************
  Defines the channels which can be converted.
*******************************************************************************/
typedef enum Adc_Channel_e {
  ADC_CHANNEL_POTENTIOMETER = 14, // PC4, ADC_IN14
  ADC_CHANNEL_TEMPERATURE   = 16, // internal temperature sensor
  ADC_CHANNEL_VREFINT       = 17  // internal reference voltage
} Adc_Channel_t;

/*******************************************************************************
  Error codes. Zero means success.
*******************************************************************************/
typedef enum Adc_Error_e {
  ADC_ERROR_NONE                = 0,  // Success.
  ADC_ERROR_GPIO_INIT           = 1,  // GPIO of the potentiometer could not be initialized.
  ADC_ERROR_INVALID_CHANNEL     = 2,  // Channel is not part of Adc_Channel_t.
  ADC_ERROR_NULL_POINTER        = 3,  // The pointer argument is NULL.
  ADC_ERROR_NOT_ENABLED         = 4,  // ADC is not enabled (calibrate first).
  ADC_ERROR_STOP_TIMEOUT        = 5,  // Running conversion did not stop (ADSTP).
  ADC_ERROR_DISABLE_TIMEOUT     = 6,  // ADC did not switch off (ADDIS).
  ADC_ERROR_CALIBRATION_TIMEOUT = 7,  // Calibration did not finish (ADCAL).
  ADC_ERROR_ENABLE_TIMEOUT      = 8,  // ADC did not become ready (ADRDY).
  ADC_ERROR_CONVERSION_TIMEOUT  = 9   // Conversion did not finish (EOC).
} Adc_Error_t;

/*******************************************************************************
  Initializes the ADC module and the required GPIO.
  Enables the required clocks and configures the ADC for single conversions with
  12-bit resolution, right alignment and software trigger. The ADC is not enabled.
  returns: Zero on success, an error code otherwise.
*******************************************************************************/
int Adc_Initialize(void);

/*******************************************************************************
  Calibrates and enables the ADC.
  May be called again at any time to repeat the calibration.
  returns: Zero on success, an error code otherwise.
*******************************************************************************/
int Adc_Calibrate(void);

/*******************************************************************************
  Performs a single conversion of the specified channel.
  channel: the channel to convert.
  value: the conversion result (0 to 4095).
  returns: Zero on success, an error code otherwise.
  The value is not changed if an error code is returned.
*******************************************************************************/
int Adc_Read(Adc_Channel_t channel, uint16_t * value);

#endif // ADC_H