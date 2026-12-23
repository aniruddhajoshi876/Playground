#ifndef LED_TRACE_H
#define LED_TRACE_H

void Trace_StackFill(void);
void Trace_Init(void);
void Trace_Poll(void);
int Trace_Write(const char *data, int length);
void Trace_UartEnter(void);
void Trace_UartExit(void);
void Trace_DmaEnter(void);
void Trace_DmaExit(void);

#endif
