#ifndef TINYRTOS_PORT_H
#define TINYRTOS_PORT_H

/**
 * FreeRTOS 风格的硬件移植层接口（对应 FreeRTOS 的 portmacro.h）
 * ---------------------------------------------------------------------
 * 移植到新 MCU/开发板时，内核文件（kernel/sem/queue/mutex.c）无需改动，
 * 只需替换本文件 + port.c + switch.s 中的体系结构相关实现：
 *   1. 中断屏蔽与临界区：portENTER_CRITICAL / portEXIT_CRITICAL 等
 *   2. 调度触发：portYIELD / portYIELD_FROM_ISR
 *   3. 时基与内核启动：vPortSetupTimerInterrupt / xPortStartScheduler
 */

#include "stm32f4xx.h"
#include <stdint.h>

/* ==================== 基础类型与栈约定 ==================== */
#define portCHAR      char
#define portFLOAT     float
#define portDOUBLE    double
#define portLONG      long
#define portSHORT     short

#define portSTACK_TYPE uint32_t
#define portBASE_TYPE  int32_t

/* Cortex-M 栈向下生长（高地址 → 低地址），8 字节对齐 */
#define portSTACK_GROWTH      (-1)
#define portBYTE_ALIGNMENT    8

#define portNOP() __asm volatile("nop")

/* ==================== 中断优先级与屏蔽阈值 ====================
 * BASEPRI 为 0x80（逻辑优先级 8，4 位优先级分组）：
 * 优先级数值 >= 8 的中断（含 PendSV=15、SVC=15）被屏蔽。
 * 若希望临界区同时屏蔽 SysTick，把 portKERNEL_BASEPRI 调到不高于
 * portSYS_TICK_PRIORITY 对应编码值（如 0x50）即可。 */
#ifndef portKERNEL_BASEPRI
#define portKERNEL_BASEPRI        0x80u
#endif
#define KERNEL_BASEPRI            portKERNEL_BASEPRI /* 兼容旧宏名 */

#define portPENDSV_PRIORITY       15    /* PendSV 必须最低，等中断退出再切换 */
#define portSVC_PRIORITY          15    /* SVC 仅首次启动用一次 */
#define portSYS_TICK_PRIORITY     5     /* 时基中断优先级 */
#define portTICK_RATE_HZ          1000u /* 内核 tick 频率：1 kHz = 1 ms */

/* ==================== 开关中断 / 临界区 ==================== */
#define portDISABLE_INTERRUPTS()  __set_BASEPRI(portKERNEL_BASEPRI)
#define portENABLE_INTERRUPTS()   __set_BASEPRI(0u)

/* 保存-恢复式屏蔽（FreeRTOS ISR 安全接口同名，任务/中断里均可用，支持嵌套）：
 *   uint32_t key = portSET_INTERRUPT_MASK_FROM_ISR();
 *   ...
 *   portCLEAR_INTERRUPT_MASK_FROM_ISR(key); */
static inline uint32_t portSetInterruptMask(void) {
  uint32_t old = __get_BASEPRI();
  __set_BASEPRI(portKERNEL_BASEPRI);
  return old;
}
#define portSET_INTERRUPT_MASK_FROM_ISR()        portSetInterruptMask()
#define portCLEAR_INTERRUPT_MASK_FROM_ISR(key)   __set_BASEPRI(key)

/* FreeRTOS 任务级临界区接口：内部维护嵌套计数，只有最外层退出才恢复 BASEPRI */
void vPortEnterCritical(void);
void vPortExitCritical(void);
#define portENTER_CRITICAL()      vPortEnterCritical()
#define portEXIT_CRITICAL()       vPortExitCritical()

/* ==================== 触发上下文切换（挂起 PendSV） ==================== */
#define portNVIC_INT_CTRL_REG     (SCB->ICSR)
#define portNVIC_PENDSVSET_BIT    (1UL << 28)

#define portYIELD()                                                          \
  do {                                                                       \
    portNVIC_INT_CTRL_REG |= portNVIC_PENDSVSET_BIT;                          \
    __DSB();                                                                 \
    __ISB();                                                                 \
  } while (0)

/* FreeRTOS 风格条件触发：x != 0 时才悬起 PendSV */
#define portYIELD_FROM_ISR(x)                                                \
  do {                                                                       \
    if ((x) != 0) {                                                          \
      portYIELD();                                                           \
    }                                                                        \
  } while (0)
#define portEND_SWITCHING_ISR(xSwitchRequired) portYIELD_FROM_ISR(xSwitchRequired)

/* ==================== 时基与调度器启动（port.c 实现） ==================== */
void vPortSetupTimerInterrupt(void); /* 配置并启动 1ms 时基中断 */
int  xPortStartScheduler(void);      /* 配置异常优先级、切 PSP、SVC 启动首任务（不返回） */

/* 系统 tick 计数（由 kernel.c 维护，os_tick 里自增） */
extern volatile uint32_t g_tick;
static inline uint32_t os_get_tick(void) { return g_tick; }

#endif /* TINYRTOS_PORT_H */
