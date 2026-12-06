#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

/*******************************************************************************
  Number of softkeys. Valid ids are 0 to DISPLAY_SOFTKEY_COUNT - 1.
*******************************************************************************/
#define DISPLAY_SOFTKEY_COUNT 4

/*******************************************************************************
  Error codes. Zero means success.
*******************************************************************************/
typedef enum Display_Error_e {
  DISPLAY_ERROR_NONE             = 0,  // Success.
  DISPLAY_ERROR_INVALID_ID       = 1,  // Id is outside 0 to DISPLAY_SOFTKEY_COUNT - 1.
  DISPLAY_ERROR_INVALID_ARGUMENT = 2,  // Text or callback is NULL, or width/height is 0.
  DISPLAY_ERROR_NOT_SET          = 3,  // No softkey was set for this id.
  DISPLAY_ERROR_LCD              = 4,  // Drawing on the LCD failed.
  DISPLAY_ERROR_TSC              = 5   // Reading the touch screen failed.
} Display_Error_t;

/*******************************************************************************
  Function pointer type used for softkey callbacks.
  id: the id of the softkey.
*******************************************************************************/
typedef void (*SoftkeyCallback_t)(int id);

/*******************************************************************************
  Displays and registers a softkey. The softkey is enabled afterwards.
  id: the id of the softkey (0 to DISPLAY_SOFTKEY_COUNT - 1).
  x, y, width, height: the rectangular area used for the softkey.
  text: a zero-terminated string which is displayed inside the softkey.
        The string is not copied, it must stay valid.
  callback: a pointer to the function which is called when the softkey is touched.
  returns: Zero on success, an error code otherwise.
  If the id is already in use, the softkey is replaced.
*******************************************************************************/
int Display_SetSoftkey(
  int id,
  uint16_t x,
  uint16_t y,
  uint16_t width,
  uint16_t height,
  char const * text,
  SoftkeyCallback_t callback);

/*******************************************************************************
  Disables the softkey with the specified id.
  returns: Zero on success, an error code otherwise.
*******************************************************************************/
int Display_DisableSoftkey(int id);

/*******************************************************************************
  Enables the softkey with the specified id.
  returns: Zero on success, an error code otherwise.
*******************************************************************************/
int Display_EnableSoftkey(int id);

/*******************************************************************************
  Checks if a softkey is touched and calls the registered callback function.
  The callback is called once per touch. The touch must be released before
  the next callback can happen.
  returns: Zero on success, an error code otherwise.
*******************************************************************************/
int Display_CheckSoftkeys(void);

#endif // DISPLAY_H
