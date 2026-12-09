#include "project.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define DEBOUNCE_MS 30u

static volatile uint32 elapsedMs = 0u;

CY_ISR(TimerTickHandler)
{
    (void)Timer_ms_ReadStatusRegister();
    elapsedMs++;
}

#define MAX_STEPS 5u
#define MAX_HOLD_MS 60000L

typedef struct
{
    uint16 angle;
    uint32 holdMs;
} ServoStep;

static ServoStep steps[MAX_STEPS];
static uint8 stepCount = 0u;

static uint32 startStep(uint8 index)
{
    char message[64];
    uint16 angle = steps[index].angle;
    uint16 pulseUs = (uint16)(1000L + (long)angle * 1000L / 180L);
    uint32 startedMs;

    PWM_Servo_WriteCompare(pulseUs);
    startedMs = elapsedMs;

    snprintf(message, sizeof(message),
             "STEP %u/%u ANGLE %u HOLD %lu ms\r\n",
             (unsigned)(index + 1u),
             (unsigned)stepCount,
             (unsigned)angle,
             (unsigned long)steps[index].holdMs);
    UART_PutString(message);

    return startedMs;
}

static void addStep(const char *arguments)
{
    char *end;
    const char *holdText;
    long angle;
    long holdMs;

    /* Перше число — кут. Після нього має бути пробіл. */
    angle = strtol(arguments, &end, 10);
    if (end == arguments || *end != ' ')
    {
        UART_PutString("ERR: use ADD angle hold_ms\r\n");
        return;
    }

    /* Друге число — витримка в мілісекундах. */
    holdText = end + 1;
    holdMs = strtol(holdText, &end, 10);
    if (end == holdText || *end != '\0')
    {
        UART_PutString("ERR: use ADD angle hold_ms\r\n");
        return;
    }

    if (angle < 0 || angle > 180)
    {
        UART_PutString("ERR: angle must be 0..180\r\n");
        return;
    }

    if (holdMs < 1 || holdMs > MAX_HOLD_MS)
    {
        UART_PutString("ERR: hold must be 1..60000 ms\r\n");
        return;
    }

    if (stepCount >= MAX_STEPS)
    {
        UART_PutString("ERR: sequence is full\r\n");
        return;
    }

    steps[stepCount].angle = (uint16)angle;
    steps[stepCount].holdMs = (uint32)holdMs;
    stepCount++;

    UART_PutString("OK: step ");
    UART_PutChar((uint8)('0' + stepCount));
    UART_PutString("/5 added\r\n");
}

static void handleCommand(const char *line, uint8 autoMode, uint8 currentStep)
{
    const char *argument;
    char *end;
    long angle;
    uint16 pulseUs;
    
    if (strcmp(line, "STATUS") == 0)
    {
        char message[80];

        if (autoMode)
        {
            snprintf(message, sizeof(message),
                     "MODE AUTO | STEP %u/%u | ANGLE %u | HOLD %lu ms\r\n",
                     (unsigned)(currentStep + 1u),
                     (unsigned)stepCount,
                     (unsigned)steps[currentStep].angle,
                     (unsigned long)steps[currentStep].holdMs);
        }
        else
        {
            snprintf(message, sizeof(message),
                     "MODE MANUAL | STEPS %u/5\r\n",
                     (unsigned)stepCount);
        }

        UART_PutString(message);
        return;
    }
    
    if (strcmp(line, "CLEAR") == 0)
    {
        if (autoMode)
        {
            UART_PutString("ERR: switch to MANUAL\r\n");
            return;
        }

        stepCount = 0u;
        UART_PutString("OK: sequence cleared\r\n");
        return;
    }
    
    if (strncmp(line, "ADD ", 4u) == 0)
    {
        if (autoMode)
        {
            UART_PutString("ERR: switch to MANUAL\r\n");
            return;
        }

        addStep(line + 4);
        return;
    }

    if (strncmp(line, "SET ", 4u) != 0)
    {
        UART_PutString("ERR: received [");
        UART_PutString(line);
        UART_PutString("]\r\n");
        return;
    }

    argument = line + 4;
    angle = strtol(argument, &end, 10);

    if (end == argument || *end != '\0' || angle < 0 || angle > 180)
    {
        UART_PutString("ERR: angle must be 0..180\r\n");
        return;
    }

    if (autoMode)
    {
        UART_PutString("ERR: switch to MANUAL\r\n");
        return;
    }

    pulseUs = (uint16)(1000L + angle * 1000L / 180L);
    PWM_Servo_WriteCompare(pulseUs);
    UART_PutString("OK\r\n");
}

int main(void)
{
    uint32 lastTickMs = 0u;
    uint32 buttonChangedMs = 0u;
    uint32 nowMs;
    uint8 lastReading;
    uint8 stableButton;
    uint8 reading;
    uint8 autoMode = 0u;
    uint8 currentStep = 0u;
    uint32 stepStartedMs = 0u;
    uint8 ch;
    
    char command[32];
    uint8 commandLength = 0u;
    uint8 commandTooLong = 0u;

    UART_Start();
    isr_Timer_ms_StartEx(TimerTickHandler);
    CyGlobalIntEnable;
    Timer_ms_Start();
    PWM_Servo_Start();

    lastReading = Pin_Button_Read();
    stableButton = lastReading;

    UART_PutString("SERVO V2 READY\r\nMODE MANUAL\r\n");

    for (;;)
    {
        nowMs = elapsedMs;
        reading = Pin_Button_Read();

        /* Запам'ятовуємо час кожної зміни сигналу кнопки. */
        if (reading != lastReading)
        {
            lastReading = reading;
            buttonChangedMs = nowMs;
        }

        /* Приймаємо новий стан після 30 мс стабільного сигналу. */
        if (reading != stableButton &&
            nowMs - buttonChangedMs >= DEBOUNCE_MS)
        {
            stableButton = reading;

            if (stableButton == 0u)
            {
                if (autoMode)
                {
                    autoMode = 0u;
                    UART_PutString("STOP\r\nMODE MANUAL\r\n");
                }
                else if (stepCount == 0u)
                {
                    UART_PutString("ERR: sequence is empty\r\n");
                }
                else
                {
                    currentStep = 0u;
                    autoMode = 1u;
                    UART_PutString("MODE AUTO\r\n");
                    stepStartedMs = startStep(currentStep);
                }
            }
        }

        if (nowMs - lastTickMs >= 1000u)
        {
            lastTickMs = nowMs;
            UART_PutString("TICK\r\n");
        }
        
        if (autoMode &&
            (elapsedMs - stepStartedMs >= steps[currentStep].holdMs))
        {
            currentStep++;

            if (currentStep < stepCount)
            {
                stepStartedMs = startStep(currentStep);
            }
            else
            {
                autoMode = 0u;
                UART_PutString("DONE\r\nMODE MANUAL\r\n");
            }
        }

        ch = UART_GetChar();

        if (ch == '\r' || ch == '\n')
        {
            if (commandTooLong)
            {
                UART_PutString("ERR: command too long\r\n");
            }
            else if (commandLength > 0u)
            {
                command[commandLength] = '\0';
                handleCommand(command, autoMode, currentStep);
            }

            commandLength = 0u;
            commandTooLong = 0u;
        }
        else if (ch != 0u && !commandTooLong)
        {
            if (commandLength < sizeof(command) - 1u)
            {
                command[commandLength++] = (char)ch;
            }
            else
            {
                commandTooLong = 1u;
            }
        }
    }
}