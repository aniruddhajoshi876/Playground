#include "boot_diag.h"
#include "main.h"

/*---------------------------------------------------------------------------
 * Bootloader receive helpers (moved from main.c)
 *-------------------------------------------------------------------------*/
#define BOOT_RECOVERY_RETRY_MS (100u)

/* Shared with usart.c callbacks. */
extern UART_HandleTypeDef huart1;
extern volatile bool     RxReady;
extern volatile uint16_t gRxArmedLen;     /* length of the armed image chunk  */
extern volatile bool     gRxErrorAbort;   /* HAL aborted the receive (ORE...) */

uint8_t                  gBootAck = 0x0;  /* 1-byte handshake receive buffer  */
static bool              sRecoveryPending = false;
static BootAbortReason   sRecoveryReason  = BOOT_ABORT_NONE;
static uint32_t          sRecoveryTick    = 0;

/* Every state transition goes through here so SystemView sees all of them. */
void Boot_SetState(BootloaderState next)
{
  const BootloaderState prev = gBootloaderStates;
  gBootloaderStates = next;
  BootDiag_StateChange((uint32_t)prev, (uint32_t)next, gBootloaderData.ImageIdx);
}

/* Arm a receive and check the result. On failure the receive never started,
 * so no callback will come: schedule a recovery instead of waiting. */
bool Boot_ArmRx(uint8_t *buf, uint16_t len)
{
  HAL_StatusTypeDef st=0;
  if (gBootloaderStates != IMAGE)
  {
	st = HAL_UART_Receive_IT(&huart1, buf, len);
  }
  else
  {
	st = HAL_UARTEx_ReceiveToIdle_DMA(&huart1, buf, len);
	__HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
  }


  if (st != HAL_OK)
  {
    BootDiag_RxArmFailed((uint32_t)st, (uint32_t)gBootloaderStates, gBootloaderData.ImageIdx);
    if (!sRecoveryPending)
    {
      sRecoveryPending = true;
      sRecoveryReason  = BOOT_ABORT_RX_ARM_FAILED;
      sRecoveryTick    = HAL_GetTick();
    }
    return false;
  }
  return true;
}

/* Fresh-handshake state: any receive is cancelled, all handshake fields and
 * the index are cleared, state is ACK and a 1-byte receive waits for 0xFF.
 * Bytes other than 0xFF are discarded in ACK, so the host can simply restart
 * the handshake. If re-arming fails, recovery is retried from the main loop. */
void Boot_ResetToHandshake(BootAbortReason reason)
{
  const uint32_t state = (uint32_t)gBootloaderStates;

  BootDiag_TransferAbort(reason, state, gBootloaderData.ImageIdx); /* no-op unless a transfer was running */
  BootDiag_HandshakeReset(reason, state);

  (void)HAL_UART_AbortReceive(&huart1);   /* RxState -> READY, no callback */
  RxReady       = false;
  gRxErrorAbort = false;
  gRxArmedLen   = 0u;

  for (uint32_t i = 0; i < sizeof(gBootloaderData.ImageSize); i++)   { gBootloaderData.ImageSize[i] = 0u; }
  for (uint32_t i = 0; i < sizeof(gBootloaderData.ExpectedCRC); i++) { gBootloaderData.ExpectedCRC[i] = 0u; }
  ImageSize = 0u;
  gBootloaderData.ImageIdx = 0u;
  Boot_SetState(ACK);
  printf("Reset to ACK state\r\n");

  gBootAck = 0x0;
  sRecoveryPending = false;
  (void)Boot_ArmRx(&gBootAck, sizeof(gBootAck));  /* sets sRecoveryPending again on failure */
}

/* Bounds-check, then arm the next image chunk. */

void Boot_ArmNextChunk(void)
{
  const uint32_t cap       = BOOT_IMAGE_CAPACITY;
  const uint32_t idx       = gBootloaderData.ImageIdx;
  const uint32_t size      = ImageSize;
  const uint32_t remaining = (size > idx) ? (size - idx) : 0u;
  const uint32_t len       = (remaining < BOOT_CHUNK_SIZE) ? remaining : BOOT_CHUNK_SIZE;

  /* Checked before the destination pointer is formed. len == 0 would make
   * HAL reject the call anyway, so treat it as the same violation. */
  if ((idx > cap) || (len > cap - idx) || (len == 0u))
  {
    BootDiag_ChunkBounds(idx, len, cap);
    Boot_ResetToHandshake(BOOT_ABORT_CHUNK_BOUNDS);
    return;
  }

  gRxArmedLen = (uint16_t)len;
  if (idx == 0u)
  {
    BootDiag_TransferStart(size);         /* immediately before the first arm */
  }

  if (gBootloaderStates == IMAGE)
  {
    if (Boot_ArmRx(gBootloaderData.DmaBuffer, (uint16_t)sizeof(gBootloaderData.DmaBuffer)))
    {
      BOOT_DIAG_CHUNK_ARMED(idx);
    }
    return;
  }

  if (Boot_ArmRx(&gBootloaderData.ImageBuffer[idx], (uint16_t)len))
  {
    BOOT_DIAG_CHUNK_ARMED(idx);
  }
}

/* Main loop: start over after a receive HAL aborted (no RxCplt will come)
 * or retry a fresh handshake periodically after a failed arm. */
void Boot_PollRecovery(void)
{
	if ((huart1.ErrorCode & HAL_UART_ERROR_ORE)) //hardware buffer has overrun
	{
	    gRxErrorAbort = true;
	    printf("UART Overrun Error\r\n");
	}

  if (sRecoveryPending && ((HAL_GetTick() - sRecoveryTick) >= BOOT_RECOVERY_RETRY_MS))
  {
    sRecoveryTick = HAL_GetTick();
    Boot_ResetToHandshake(sRecoveryReason);
	printf("Recovery Reason: %u", sRecoveryReason);
  }
}
