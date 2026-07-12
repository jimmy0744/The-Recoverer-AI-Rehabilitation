/**************************************************************************//**
 * @file     m55m1_uart_receiver_main.c
 * @brief    Receive text lines from ESP32 TriAnswer BLE bridge over UART1.
 *
 * Data path:
 *   TriAnswer BLE -> ESP32 -> UART1 RX on M55M1 -> debug console printf
 *
 * Assumptions:
 *   Board: NuMaker-X-M55M1D
 *   ESP32 GPIO17 / TX2 -> M55M1 UART1 RX PA.8
 *   ESP32 GPIO16 / RX2 <- M55M1 UART1 TX PA.9, optional
 *   Baud: 115200 8N1
 *
 * Expected lines from ESP32:
 *   TRI_STATUS,BOOT
 *   TRI_STATUS,SCANNING,...
 *   TRI_STATUS,CONNECTED,...
 *   TRI_HEX,01 02 A0 FF
 ******************************************************************************/
#include <stdio.h>
#include <string.h>
#include "NuMicro.h"

#define BRIDGE_UART               UART1
#define BRIDGE_UART_MODULE        UART1_MODULE
#define BRIDGE_UART_RST           SYS_UART1RST
#define BRIDGE_UART_BAUD          115200
#define RX_LINE_MAX               256U

static char g_rxLine[RX_LINE_MAX];
static uint32_t g_rxLineLength = 0;
static uint32_t g_statusLineCount = 0;
static uint32_t g_triHexLineCount = 0;
static uint32_t g_otherLineCount = 0;
static uint32_t g_overflowCount = 0;

static void handle_bridge_line(const char *line)
{
    if (strncmp(line, "TRI_STATUS,", 11) == 0)
    {
        ++g_statusLineCount;
        printf("[ESP32 status %lu] %s\n", g_statusLineCount, line);
    }
    else if (strncmp(line, "TRI_HEX,", 8) == 0)
    {
        ++g_triHexLineCount;
        printf("[TriAnswer data %lu] %s\n", g_triHexLineCount, line);
    }
    else
    {
        ++g_otherLineCount;
        printf("[ESP32 line %lu] %s\n", g_otherLineCount, line);
    }
}

static void feed_bridge_byte(uint8_t byte)
{
    if (byte == '\r')
    {
        return;
    }

    if (byte == '\n')
    {
        g_rxLine[g_rxLineLength] = '\0';

        if (g_rxLineLength > 0U)
        {
            handle_bridge_line(g_rxLine);
        }

        g_rxLineLength = 0U;
        return;
    }

    if (g_rxLineLength + 1U < RX_LINE_MAX)
    {
        g_rxLine[g_rxLineLength++] = (char)byte;
    }
    else
    {
        ++g_overflowCount;
        g_rxLine[RX_LINE_MAX - 1U] = '\0';
        printf("[WARN] UART line too long, dropping buffer. overflow=%lu partial=%s\n",
               g_overflowCount,
               g_rxLine);
        g_rxLineLength = 0U;
    }
}

void SYS_Init(void)
{
    CLK_EnableXtalRC(CLK_SRCCTL_HIRCEN_Msk);
    CLK_WaitClockReady(CLK_STATUS_HIRCSTB_Msk);

    CLK_SetBusClock(CLK_SCLKSEL_SCLKSEL_APLL0, CLK_APLLCTL_APLLSRC_HXT, FREQ_220MHZ);
    SystemCoreClockUpdate();

    CLK_SetModuleClock(BRIDGE_UART_MODULE, CLK_UARTSEL0_UART1SEL_HIRC, CLK_UARTDIV0_UART1DIV(1));
    CLK_EnableModuleClock(BRIDGE_UART_MODULE);

    SetDebugUartCLK();

    SetDebugUartMFP();
    SET_UART1_RXD_PA8();
    SET_UART1_TXD_PA9();
}

static void BridgeUart_Init(void)
{
    SYS_ResetModule(BRIDGE_UART_RST);
    UART_Open(BRIDGE_UART, BRIDGE_UART_BAUD);
}

int32_t main(void)
{
#if defined(__GNUC__) && !defined(__ARMCC_VERSION) && defined(OS_USE_SEMIHOSTING)
    extern void initialise_monitor_handles(void);
#endif

    SYS_UnlockReg();
    SYS_Init();

#if defined(__GNUC__) && !defined(__ARMCC_VERSION) && defined(OS_USE_SEMIHOSTING)
    initialise_monitor_handles();
#endif

    InitDebugUart();
    BridgeUart_Init();
    SYS_LockReg();

    printf("\n\nCPU @ %d Hz\n", SystemCoreClock);
    printf("M55M1 TriAnswer UART receiver\n");
    printf("Listening on UART1 PA.8(RX) / PA.9(TX) @ %d baud\n", BRIDGE_UART_BAUD);
    printf("Waiting for TRI_STATUS and TRI_HEX lines from ESP32...\n\n");

    while (1)
    {
        while (UART_IS_RX_READY(BRIDGE_UART))
        {
            feed_bridge_byte((uint8_t)UART_READ(BRIDGE_UART));
        }
    }
}
