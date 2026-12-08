#include <LiquidCrystal.h>
#include <Wire.h>
#include <avr/interrupt.h>

// ============================================================
// CPE FINAL PROJECT
// Ambient Sound Detector
//
// Parker Lewallen
// Maximilian Figueroa
// Jalen Atkins
 
// ============================================================
// LCD AND RTC
//
// These libraries are allowed because we did not previously
// replace them with manual code in our labs.
// ============================================================

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);


// ============================================================
// MANUAL UART REGISTER POINTERS
// Replaces Serial.begin(), Serial.print(), Serial.read(), etc.
// ============================================================

#define RDA 0x80
#define TBE 0x20

volatile unsigned char *myUCSR0A =
  (unsigned char *) 0x00C0;

volatile unsigned char *myUCSR0B =
  (unsigned char *) 0x00C1;

volatile unsigned char *myUCSR0C =
  (unsigned char *) 0x00C2;

volatile unsigned int *myUBRR0 =
  (unsigned int *) 0x00C4;

volatile unsigned char *myUDR0 =
  (unsigned char *) 0x00C6;


// ============================================================
// MANUAL ADC REGISTER POINTERS
// Replaces analogRead()
// ============================================================

volatile unsigned char *my_ADMUX =
  (unsigned char *) 0x7C;

volatile unsigned char *my_ADCSRB =
  (unsigned char *) 0x7B;

volatile unsigned char *my_ADCSRA =
  (unsigned char *) 0x7A;

volatile unsigned int *my_ADC_DATA =
  (unsigned int *) 0x78;


// ============================================================
// PORT B
//
// PB4 = Green sound indicator
// PB5 = Yellow sound indicator
// PB6 = Buzzer
// PB7 = Red sound indicator
// ============================================================

volatile unsigned char *my_PINB =
  (unsigned char *) 0x23;

volatile unsigned char *my_DDRB =
  (unsigned char *) 0x24;

volatile unsigned char *my_PORTB =
  (unsigned char *) 0x25;


// ============================================================
// PORT H
//
// PH3 = OFF state LED
// PH4 = IDLE state LED
// PH5 = ACTIVE state LED
// PH6 = ERROR state LED
// ============================================================

volatile unsigned char *my_PINH =
  (unsigned char *) 0x100;

volatile unsigned char *my_DDRH =
  (unsigned char *) 0x101;

volatile unsigned char *my_PORTH =
  (unsigned char *) 0x102;


// ============================================================
// PORT E
//
// PE4 = ON button / INT4
// PE5 = OFF button
// ============================================================

volatile unsigned char *my_PINE =
  (unsigned char *) 0x2C;

volatile unsigned char *my_DDRE =
  (unsigned char *) 0x2D;

volatile unsigned char *my_PORTE =
  (unsigned char *) 0x2E;


// ============================================================
// PORT G
//
// PG5 = RESET button
// ============================================================

volatile unsigned char *my_PING =
  (unsigned char *) 0x32;

volatile unsigned char *my_DDRG =
  (unsigned char *) 0x33;

volatile unsigned char *my_PORTG =
  (unsigned char *) 0x34;


// ============================================================
// EXTERNAL INTERRUPT REGISTERS
// Used instead of attachInterrupt()
// ============================================================

volatile unsigned char *my_EICRB =
  (unsigned char *) 0x6A;

volatile unsigned char *my_EIMSK =
  (unsigned char *) 0x3D;

volatile unsigned char *my_EIFR =
  (unsigned char *) 0x3C;


// ============================================================
// TIMER 1
//
// Used to generate buzzer tone.
// Replaces tone()
// ============================================================

volatile unsigned char *myTCCR1A =
  (unsigned char *) 0x80;

volatile unsigned char *myTCCR1B =
  (unsigned char *) 0x81;

volatile unsigned char *myTCCR1C =
  (unsigned char *) 0x82;

volatile unsigned int *myTCNT1 =
  (unsigned int *) 0x84;

volatile unsigned char *myTIMSK1 =
  (unsigned char *) 0x6F;

volatile unsigned char *myTIFR1 =
  (unsigned char *) 0x36;


// ============================================================
// TIMER 3
//
// Generates a 10 ms system time base.
// This lets us avoid delay() and millis().
// ============================================================

volatile unsigned char *myTCCR3A =
  (unsigned char *) 0x90;

volatile unsigned char *myTCCR3B =
  (unsigned char *) 0x91;

volatile unsigned int *myTCNT3 =
  (unsigned int *) 0x94;

volatile unsigned int *myOCR3A =
  (unsigned int *) 0x98;

volatile unsigned char *myTIMSK3 =
  (unsigned char *) 0x71;


// ============================================================
// MACHINE STATES
// ============================================================

enum SystemState
{
  STATE_OFF,
  STATE_IDLE,
  STATE_ACTIVE,
  STATE_ERROR
};

SystemState currentState = STATE_OFF;


// ============================================================
// GLOBAL VARIABLES
// ============================================================

volatile bool onInterruptFlag = false;

volatile unsigned long tick10ms = 0;

volatile bool redFlashState = false;

unsigned int soundValue = 0;
unsigned int thresholdValue = 500;

bool rtcOK = false;

unsigned long lastSampleTick = 0;
unsigned long lastLCDTick = 0;
unsigned long lastLogTick = 0;

bool previousOffButton = false;
bool previousResetButton = false;

unsigned int sensorRailCount = 0;


// ============================================================
// UART FUNCTIONS
// ============================================================

void U0init(unsigned long baud)
{
  unsigned long FCPU = 16000000;

  unsigned int tbaud =
    (FCPU / 16 / baud - 1);

  *myUCSR0A = 0x00;

  *myUCSR0B = 0x18;

  *myUCSR0C = 0x06;

  *myUBRR0 = tbaud;
}


unsigned char U0kbhit()
{
  return (*myUCSR0A & RDA);
}


unsigned char U0getchar()
{
  while (!U0kbhit())
  {
  }

  return *myUDR0;
}


void U0putchar(unsigned char data)
{
  while (!(*myUCSR0A & TBE))
  {
  }

  *myUDR0 = data;
}


void UART_print(const char *text)
{
  while (*text != '\0')
  {
    U0putchar(*text);
    text++;
  }
}


void UART_printNumber(unsigned int value)
{
  char buffer[6];

  int index = 0;

  if (value == 0)
  {
    U0putchar('0');
    return;
  }

  while (value > 0)
  {
    buffer[index] =
      (value % 10) + '0';

    value = value / 10;

    index++;
  }

  while (index > 0)
  {
    index--;

    U0putchar(buffer[index]);
  }
}


void UART_print2Digits(unsigned char value)
{
  U0putchar((value / 10) + '0');
  U0putchar((value % 10) + '0');
}


// ============================================================
// ADC FUNCTIONS
// ============================================================

void adc_init()
{
  // AVCC reference
  // Right adjusted
  // ADC channel 0 initially
  *my_ADMUX = 0x40;

  *my_ADCSRB = 0x00;

  // Enable ADC
  // Prescaler = 128
  *my_ADCSRA = 0x87;
}


// Returns 0xFFFF if conversion times out
unsigned int adc_read(unsigned char channel)
{
  // Select ADC channel
  *my_ADMUX =
    0x40 | (channel & 0x07);

  // Start conversion
  *my_ADCSRA |= 0x40;

  unsigned long timeout = 0;

  // Wait for conversion
  while (*my_ADCSRA & 0x40)
  {
    timeout++;

    if (timeout > 60000)
    {
      return 0xFFFF;
    }
  }

  return (*my_ADC_DATA & 0x03FF);
}


// ============================================================
// BUTTON FUNCTIONS
// ============================================================

bool offButtonPressed()
{
  // Active LOW
  return ((*my_PINE & 0x20) == 0);
}


bool resetButtonPressed()
{
  // Active LOW
  return ((*my_PING & 0x20) == 0);
}


// ============================================================
// STATE LED FUNCTIONS
// ============================================================

void clearStateLEDs()
{
  // Clear PH3, PH4, PH5, PH6
  *my_PORTH &= 0x87;
}


void updateStateLEDs()
{
  clearStateLEDs();

  switch (currentState)
  {
    case STATE_OFF:
      *my_PORTH |= 0x08;
      break;

    case STATE_IDLE:
      *my_PORTH |= 0x10;
      break;

    case STATE_ACTIVE:
      *my_PORTH |= 0x20;
      break;

    case STATE_ERROR:
      *my_PORTH |= 0x40;
      break;
  }
}


// ============================================================
// SOUND INDICATOR FUNCTIONS
// ============================================================

void soundIndicatorsOff()
{
  // PB4, PB5, PB7 OFF
  // Leave PB6 buzzer untouched
  *my_PORTB &= 0x4F;
}


void greenIndicator()
{
  soundIndicatorsOff();

  *my_PORTB |= 0x10;
}


void yellowIndicator()
{
  soundIndicatorsOff();

  *my_PORTB |= 0x20;
}


void redIndicatorOn()
{
  soundIndicatorsOff();

  *my_PORTB |= 0x80;
}


void redIndicatorOff()
{
  *my_PORTB &= 0x7F;
}


// ============================================================
// TIMER 1 BUZZER FUNCTIONS
// ============================================================

void buzzerOn()
{
  // PB6 output
  *my_DDRB |= 0x40;

  // Normal Timer1 mode
  *myTCCR1A = 0x00;

  // Preload for approximately 1 kHz tone
  // Prescaler 8
  *myTCNT1 = 64536;

  // Enable overflow interrupt
  *myTIMSK1 |= 0x01;

  // Start Timer1, prescaler = 8
  *myTCCR1B = 0x02;
}


void buzzerOff()
{
  // Stop timer
  *myTCCR1B = 0x00;

  // Disable overflow interrupt
  *myTIMSK1 &= 0xFE;

  // Buzzer output LOW
  *my_PORTB &= 0xBF;
}


// Timer1 overflow interrupt
ISR(TIMER1_OVF_vect)
{
  // Reload timer
  *myTCNT1 = 64536;

  // Toggle PB6
  *my_PORTB ^= 0x40;
}


// ============================================================
// TIMER 3
//
// Creates 10 ms timing intervals.
// ============================================================

void timer3_init()
{
  *myTCCR3A = 0x00;

  // CTC mode
  // Prescaler = 64
  *myTCCR3B = 0x0B;

  // 16 MHz / 64 = 250 kHz
  //
  // 2500 counts = 10 ms
  *myOCR3A = 2499;

  // Enable Compare Match A interrupt
  *myTIMSK3 |= 0x02;
}


ISR(TIMER3_COMPA_vect)
{
  tick10ms++;

  static unsigned char flashCounter = 0;

  flashCounter++;

  // 50 x 10 ms = 500 ms
  if (flashCounter >= 50)
  {
    flashCounter = 0;

    redFlashState = !redFlashState;
  }
}


// ============================================================
// ON BUTTON INTERRUPT
//
// INT4 = Arduino Mega pin 2
// ============================================================

void onInterrupt_init()
{
  // PE4 and PE5 input
  *my_DDRE &= 0xCF;

  // Internal pull-ups
  *my_PORTE |= 0x30;

  // INT4 falling edge
  //
  // ISC41 = 1
  // ISC40 = 0
  *my_EICRB &= 0xFC;
  *my_EICRB |= 0x02;

  // Clear pending INT4 flag
  *my_EIFR |= 0x10;

  // Enable INT4
  *my_EIMSK |= 0x10;
}


ISR(INT4_vect)
{
  // Do very little work inside ISR.
  onInterruptFlag = true;
}


// ============================================================
// RTC / SERIAL LOGGING
// ============================================================

unsigned char bcdToDec(unsigned char value)
{
  return ((value / 16) * 10) + (value % 16);
}


bool rtcReadTime(unsigned char *hour,
                 unsigned char *minute,
                 unsigned char *second)
{
  Wire.beginTransmission(0x68);

  // Start at seconds register
  Wire.write(0x00);

  if (Wire.endTransmission() != 0)
  {
    return false;
  }

  Wire.requestFrom(0x68, 3);

  if (Wire.available() < 3)
  {
    return false;
  }

  unsigned char rawSecond = Wire.read();
  unsigned char rawMinute = Wire.read();
  unsigned char rawHour   = Wire.read();

  rawSecond &= 0x7F;
  rawMinute &= 0x7F;
  rawHour   &= 0x3F;

  *second = bcdToDec(rawSecond);
  *minute = bcdToDec(rawMinute);
  *hour   = bcdToDec(rawHour);

  return true;
}


void logTime()
{
  if (!rtcOK)
  {
    UART_print("[NO RTC]");
    return;
  }

  unsigned char hour;
  unsigned char minute;
  unsigned char second;

  if (!rtcReadTime(&hour, &minute, &second))
  {
    UART_print("[RTC READ ERROR]");
    return;
  }

  UART_print2Digits(hour);
  U0putchar(':');

  UART_print2Digits(minute);
  U0putchar(':');

  UART_print2Digits(second);
}


void logEvent(const char *event)
{
  logTime();

  UART_print(" - ");

  UART_print(event);

  UART_print("\r\n");
}


void logReading()
{
  logTime();

  UART_print(" - Sound ADC: ");

  UART_printNumber(soundValue);

  UART_print("  Threshold: ");

  UART_printNumber(thresholdValue);

  UART_print("\r\n");
}


// ============================================================
// STATE FUNCTIONS
// ============================================================

const char *stateName()
{
  switch (currentState)
  {
    case STATE_OFF:
      return "OFF";

    case STATE_IDLE:
      return "IDLE";

    case STATE_ACTIVE:
      return "ACTIVE";

    case STATE_ERROR:
      return "ERROR";
  }

  return "UNKNOWN";
}


void changeState(SystemState newState)
{
  if (currentState == newState)
  {
    return;
  }

  currentState = newState;

  updateStateLEDs();

  switch (currentState)
  {
    case STATE_OFF:

      buzzerOff();
      soundIndicatorsOff();

      logEvent("Entered OFF state");

      break;


    case STATE_IDLE:

      buzzerOff();

      logEvent("Entered IDLE state");

      break;


    case STATE_ACTIVE:

      buzzerOn();

      logEvent("Entered ACTIVE state - threshold exceeded");

      break;


    case STATE_ERROR:

      buzzerOff();
      soundIndicatorsOff();

      logEvent("ERROR - sensor or ADC fault");

      break;
  }
}


// ============================================================
// LCD
// ============================================================

void updateLCD()
{
  lcd.setCursor(0, 0);

  if (currentState == STATE_OFF)
  {
    lcd.print("System OFF      ");
  }
  else if (currentState == STATE_ERROR)
  {
    lcd.print("SENSOR ERROR    ");
  }
  else
  {
    lcd.print("S:");
    lcd.print(soundValue);

    lcd.print(" T:");
    lcd.print(thresholdValue);

    lcd.print("     ");
  }


  lcd.setCursor(0, 1);

  lcd.print("State:");

  lcd.print(stateName());

  lcd.print("       ");
}


// ============================================================
// ERROR CHECK
// ============================================================

bool sensorError(unsigned int value)
{
  if (value == 0xFFFF)
  {
    return true;
  }

  // Detect a sensor stuck at an ADC rail.
  //
  // This is only a simple prototype fault test.
  if ((value == 0) || (value == 1023))
  {
    sensorRailCount++;

    // About 5 seconds of repeated rail readings
    if (sensorRailCount >= 25)
    {
      return true;
    }
  }
  else
  {
    sensorRailCount = 0;
  }

  return false;
}


// ============================================================
// SOUND OUTPUT LOGIC
// ============================================================

void updateSoundIndicators()
{
  if (currentState == STATE_OFF ||
      currentState == STATE_ERROR)
  {
    soundIndicatorsOff();

    return;
  }


  if (currentState == STATE_ACTIVE)
  {
    if (redFlashState)
    {
      redIndicatorOn();
    }
    else
    {
      redIndicatorOff();
    }

    return;
  }


  // IDLE state
  //
  // Yellow warning starts approximately 10%
  // below the selected threshold.

  unsigned int warningMargin =
    thresholdValue / 10;

  if (warningMargin < 20)
  {
    warningMargin = 20;
  }


  if (soundValue >=
      (thresholdValue - warningMargin))
  {
    yellowIndicator();
  }
  else
  {
    greenIndicator();
  }
}


// ============================================================
// SETUP
// ============================================================

void setup()
{
  // ----------------------------------------------------------
  // Manual UART
  // ----------------------------------------------------------

  U0init(9600);


  // ----------------------------------------------------------
  // Manual ADC
  // ----------------------------------------------------------

  adc_init();


  // ----------------------------------------------------------
  // PORT B outputs
  //
  // PB4 = Green
  // PB5 = Yellow
  // PB6 = Buzzer
  // PB7 = Red
  // ----------------------------------------------------------

  *my_DDRB |= 0xF0;

  *my_PORTB &= 0x0F;


  // ----------------------------------------------------------
  // PORT H state LED outputs
  //
  // PH3 through PH6
  // ----------------------------------------------------------

  *my_DDRH |= 0x78;

  *my_PORTH &= 0x87;


  // ----------------------------------------------------------
  // RESET button PG5 input with pull-up
  // ----------------------------------------------------------

  *my_DDRG &= 0xDF;

  *my_PORTG |= 0x20;


  // ----------------------------------------------------------
  // ON and OFF buttons
  // ----------------------------------------------------------

  onInterrupt_init();


  // ----------------------------------------------------------
  // LCD
  // ----------------------------------------------------------

  lcd.begin(16, 2);


  // ----------------------------------------------------------
  // RTC
  // ----------------------------------------------------------

  Wire.begin();

  Wire.beginTransmission(0x68);

  if (Wire.endTransmission() == 0)
  {
    rtcOK = true;
    UART_print("RTC detected\r\n");
  }
  else
  {
    rtcOK = false;
    UART_print("RTC NOT detected\r\n");
  }


  // ----------------------------------------------------------
  // Timer3 system timing
  // ----------------------------------------------------------

  timer3_init();


  // ----------------------------------------------------------
  // Enable global interrupts manually
  // ----------------------------------------------------------

  asm volatile("sei");


  // ----------------------------------------------------------
  // Initial state
  // ----------------------------------------------------------

  currentState = STATE_OFF;

  updateStateLEDs();

  buzzerOff();

  soundIndicatorsOff();

  lcd.clear();

  updateLCD();

  logEvent("System initialized in OFF state");
}


// ============================================================
// MAIN LOOP
// ============================================================

void loop()
{
  unsigned long currentTick = tick10ms;


  // ==========================================================
  // ON BUTTON INTERRUPT
  //
  // Only OFF -> IDLE
  // ==========================================================

  if (onInterruptFlag)
  {
    onInterruptFlag = false;

    if (currentState == STATE_OFF)
    {
      changeState(STATE_IDLE);
    }
  }


  // ==========================================================
  // OFF BUTTON
  //
  // Any state -> OFF
  // ==========================================================

  bool offNow = offButtonPressed();

  if (offNow && !previousOffButton)
  {
    changeState(STATE_OFF);
  }

  previousOffButton = offNow;


  // ==========================================================
  // RESET BUTTON
  //
  // Returns system to IDLE from any state.
  // Also clears ERROR.
  // ==========================================================

  bool resetNow = resetButtonPressed();

  if (resetNow && !previousResetButton)
  {
    sensorRailCount = 0;

    buzzerOff();

    changeState(STATE_IDLE);

    logEvent("RESET pressed");
  }

  previousResetButton = resetNow;


  // ==========================================================
  // OFF STATE
  //
  // No sensor monitoring.
  // ==========================================================

  if (currentState == STATE_OFF)
  {
    soundIndicatorsOff();

    buzzerOff();
  }


  // ==========================================================
  // SENSOR SAMPLING
  //
  // Every 20 ms
  // ==========================================================

  if ((currentState == STATE_IDLE ||
       currentState == STATE_ACTIVE) &&
      (currentTick - lastSampleTick >= 2))
  {
    lastSampleTick = currentTick;


    // --------------------------------------------
    // ADC0 = sound sensor
    // --------------------------------------------

    unsigned int newSound =
      adc_read(0);


    // --------------------------------------------
    // ADC1 = threshold potentiometer
    // --------------------------------------------

    unsigned int newThreshold =
      adc_read(1);


    // --------------------------------------------
    // Sensor / ADC error
    // --------------------------------------------

    if (sensorError(newSound) ||
        newThreshold == 0xFFFF)
    {
      changeState(STATE_ERROR);
    }
    else
    {
      soundValue = newSound;

      thresholdValue = newThreshold;


      // Avoid extremely tiny threshold settings
      if (thresholdValue < 50)
      {
        thresholdValue = 50;
      }


      // ==========================================
      // IDLE -> ACTIVE
      // ==========================================

      if (currentState == STATE_IDLE)
      {
        if (soundValue >= thresholdValue)
        {
          changeState(STATE_ACTIVE);
        }
      }


      // ==========================================
      // ACTIVE -> IDLE
      //
      // Small hysteresis prevents rapid switching
      // around the threshold.
      // ==========================================

      else if (currentState == STATE_ACTIVE)
      {
        unsigned int hysteresis = 20;

        if (soundValue + hysteresis <
            thresholdValue)
        {
          changeState(STATE_IDLE);
        }
      }
    }
  }


  // ==========================================================
  // ERROR STATE
  //
  // ERROR remains latched until RESET.
  // ==========================================================

  if (currentState == STATE_ERROR)
  {
    buzzerOff();

    soundIndicatorsOff();
  }


  // ==========================================================
  // UPDATE GREEN / YELLOW / RED INDICATORS
  // ==========================================================

  updateSoundIndicators();


  // ==========================================================
  // UPDATE LCD EVERY 200 ms
  // ==========================================================

  if (currentTick - lastLCDTick >= 20)
  {
    lastLCDTick = currentTick;

    updateLCD();
  }


  // ==========================================================
  // SERIAL LOG EVERY 1 SECOND
  //
  // Only while monitoring.
  // ==========================================================

  if ((currentState == STATE_IDLE ||
       currentState == STATE_ACTIVE) &&
      (currentTick - lastLogTick >= 100))
  {
    lastLogTick = currentTick;

    logReading();
  }
}