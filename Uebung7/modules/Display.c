// Include module header files.
#include "Display.h"
#include "Lcd.h"
#include "../Tsc.h"

// Include C standard library header files.
#include <stdbool.h>
#include <stddef.h>

// Colors declared in Lcd.h. They are not defined anywhere else.
RGB565_t const RGB565_BLACK = { .R = 0,  .G = 0,  .B = 0  };
RGB565_t const RGB565_GREY  = { .R = 16, .G = 32, .B = 16 };
RGB565_t const RGB565_WHITE = { .R = 31, .G = 63, .B = 31 };
RGB565_t const RGB565_RED   = { .R = 31, .G = 0,  .B = 0  };
RGB565_t const RGB565_GREEN = { .R = 0,  .G = 63, .B = 0  };
RGB565_t const RGB565_BLUE  = { .R = 0,  .G = 0,  .B = 31 };

// Debug values for the Watch window.
volatile uint32_t Display_DebugCalls = 0;      // counts calls of Display_CheckSoftkeys
volatile int      Display_DebugTscError = 0;   // return value of Tsc_Read
volatile bool     Display_DebugTouched = false;
volatile uint16_t Display_DebugXTsc = 0;
volatile uint16_t Display_DebugYTsc = 0;
volatile uint16_t Display_DebugXLcd = 0;
volatile uint16_t Display_DebugYLcd = 0;

// Number of touch samples which are averaged for one check.
#define DISPLAY_TOUCH_SAMPLES 4


/*******************************************************************************
  Private
*******************************************************************************/

typedef struct Softkey_s
{
  bool used;
  bool enabled;
  uint16_t x;
  uint16_t y;
  uint16_t width;
  uint16_t height;
  char const * text;
  SoftkeyCallback_t callback;
} Softkey_t;

static Softkey_t softkeys[DISPLAY_SOFTKEY_COUNT];

// True after a callback was called, until the touch is released.
static bool touchHandled = false;

static bool Display_IsValidId(int id)
{
  return (id >= 0) && (id < DISPLAY_SOFTKEY_COUNT);
}

// Draws the softkey: enabled = blue, disabled = grey. Text is centered.
static int Display_DrawSoftkey(Softkey_t const * softkey)
{
  RGB565_t background = softkey->enabled ? RGB565_BLUE : RGB565_GREY;
  RGB565_t foreground = softkey->enabled ? RGB565_WHITE : RGB565_BLACK;

  if(Lcd_FillRectangle(softkey->x, softkey->y,
                       softkey->width, softkey->height, background))
  {
    return DISPLAY_ERROR_LCD;
  }

  // Width of the text in pixels.
  uint_fast16_t textWidth = 0;
  for(char const * c = softkey->text; *c != '\0'; c++)
  {
    Glyph_t const * glyph = Consolas.GetGlyph(*c);
    if(glyph != NULL)
    {
      textWidth += glyph->Width;
    }
  }

  uint_fast16_t textX = softkey->x;
  if(softkey->width > textWidth)
  {
    textX += (softkey->width - textWidth) / 2;
  }

  uint_fast16_t textY = softkey->y;
  if(softkey->height > Consolas.LineHeight)
  {
    textY += (softkey->height - Consolas.LineHeight) / 2;
  }

  if(Lcd_Print(textX, textY, softkey->text, foreground, background, &Consolas))
  {
    return DISPLAY_ERROR_LCD;
  }

  return DISPLAY_ERROR_NONE;
}

static int Display_SetEnabled(int id, bool enabled)
{
  if(!Display_IsValidId(id))
  {
    return DISPLAY_ERROR_INVALID_ID;
  }
  if(!softkeys[id].used)
  {
    return DISPLAY_ERROR_NOT_SET;
  }

  softkeys[id].enabled = enabled;
  return Display_DrawSoftkey(&softkeys[id]);
}


/*******************************************************************************
  Public
*******************************************************************************/

int Display_SetSoftkey(
  int id,
  uint16_t x,
  uint16_t y,
  uint16_t width,
  uint16_t height,
  char const * text,
  SoftkeyCallback_t callback)
{
  if(!Display_IsValidId(id))
  {
    return DISPLAY_ERROR_INVALID_ID;
  }
  if((text == NULL) || (callback == NULL) || (width == 0) || (height == 0))
  {
    return DISPLAY_ERROR_INVALID_ARGUMENT;
  }

  softkeys[id].used = true;
  softkeys[id].enabled = true;
  softkeys[id].x = x;
  softkeys[id].y = y;
  softkeys[id].width = width;
  softkeys[id].height = height;
  softkeys[id].text = text;
  softkeys[id].callback = callback;

  return Display_DrawSoftkey(&softkeys[id]);
}

int Display_DisableSoftkey(int id)
{
  return Display_SetEnabled(id, false);
}

int Display_EnableSoftkey(int id)
{
  return Display_SetEnabled(id, true);
}

int Display_CheckSoftkeys(void)
{
  bool touched = false;
  uint16_t xTsc = 0;
  uint16_t yTsc = 0;

  Display_DebugCalls++;
  int tscError = Tsc_Read(&touched, &xTsc, &yTsc, DISPLAY_TOUCH_SAMPLES);
  Display_DebugTscError = tscError;
  Display_DebugTouched = touched;
  Display_DebugXTsc = xTsc;
  Display_DebugYTsc = yTsc;

  // Touch released: the next touch may call a callback again.
  if(!touched)
  {
    touchHandled = false;
    return DISPLAY_ERROR_NONE;
  }

  if(tscError)
  {
    return DISPLAY_ERROR_TSC;
  }

  // Same touch as before: callback was already called.
  if(touchHandled)
  {
    return DISPLAY_ERROR_NONE;
  }

  uint16_t xLcd = 0;
  uint16_t yLcd = 0;
  Tsc_ConvertToLcd(xTsc, yTsc, &xLcd, &yLcd);
  Display_DebugXLcd = xLcd;
  Display_DebugYLcd = yLcd;

  for(int id = 0; id < DISPLAY_SOFTKEY_COUNT; id++)
  {
    Softkey_t const * softkey = &softkeys[id];

    if(softkey->used && softkey->enabled
       && (xLcd >= softkey->x) && (xLcd < softkey->x + softkey->width)
       && (yLcd >= softkey->y) && (yLcd < softkey->y + softkey->height))
    {
      touchHandled = true;
      softkey->callback(id);
      break;
    }
  }

  return DISPLAY_ERROR_NONE;
}
