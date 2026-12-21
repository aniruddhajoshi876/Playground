#include "led_trace.h"
#include "boot_diag.h"
#include "SEGGER_RTT.h"

#if BOOT_DIAG_TRACE_USART_ISR || BOOT_DIAG_TRACE_DMA_ISR || BOOT_DIAG_TRACE_RX_CALLBACK
  #include "SEGGER_SYSVIEW.h"
#endif

#if BOOT_DIAG_TRACE_DMA_ISR
  #define BOOT_DIAG_DMA_ISR_ENTER()   SEGGER_SYSVIEW_RecordEnterISR()
  #define BOOT_DIAG_DMA_ISR_EXIT()    SEGGER_SYSVIEW_RecordExitISR()
#else
  #define BOOT_DIAG_DMA_ISR_ENTER()   ((void)0)
  #define BOOT_DIAG_DMA_ISR_EXIT()    ((void)0)
#endif

#if BOOT_DIAG_TRACE_RX_CALLBACK
  #define TRACE_RX_START()     SEGGER_SYSVIEW_MarkStart(BOOT_MARKER_UART_RX_CPLT)
  #define TRACE_RX_STOP()      SEGGER_SYSVIEW_MarkStop(BOOT_MARKER_UART_RX_CPLT)
#else
  #define TRACE_RX_START()     ((void)0)
  #define TRACE_RX_STOP()      ((void)0)
#endif

#if BOOT_DIAG_TRACE_USART_ISR
  #define BOOT_DIAG_ISR_ENTER()       SEGGER_SYSVIEW_RecordEnterISR()
  #define BOOT_DIAG_ISR_EXIT()        SEGGER_SYSVIEW_RecordExitISR()
#else
  #define BOOT_DIAG_ISR_ENTER()       ((void)0)
  #define BOOT_DIAG_ISR_EXIT()        ((void)0)
#endif

static volatile bool ready;

void BootDiag_RxStart(void) { if (ready) TRACE_RX_START(); }
void BootDiag_RxStop(void)  { if (ready) TRACE_RX_STOP(); }

void Trace_StackFill(void) { BootDiag_StackFill(); }
void Trace_Poll(void) { BootDiag_Poll(); }

void Trace_Init(void)
{
  SEGGER_RTT_Init();
  BootDiag_InitTraceOnly();
  ready = true;
  BootDiag_StateChange(gBootloaderStates, gBootloaderStates, gBootloaderData.ImageIdx);
  static const char banner[] = "Led started, Bank A\r\n";
  Trace_Write(banner, sizeof(banner) - 1);
}

int Trace_Write(const char *data, int length)
{
  if (!data || length <= 0) return 0;
  BootDiag_ConsoleWrite(data, length);
  return (int)SEGGER_RTT_Write(0, data, (unsigned)length);
}

void Trace_UartEnter(void) { if (ready) BOOT_DIAG_ISR_ENTER(); }
void Trace_UartExit(void)  { if (ready) BOOT_DIAG_ISR_EXIT(); }
void Trace_DmaEnter(void)  { if (ready) BOOT_DIAG_DMA_ISR_ENTER(); }
void Trace_DmaExit(void)   { if (ready) BOOT_DIAG_DMA_ISR_EXIT(); }
