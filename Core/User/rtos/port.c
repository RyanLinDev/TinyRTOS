/**
 * FreeRTOS 风格的硬件移植层实现（对应 FreeRTOS 的 port.c）
 * 依赖 switch.s（对应 FreeRTOS 的 portASM.S）提供 PendSV_Handler / SVC_Handler。
 */
#include "port.h"
#include "kernel.h"

/* 任务级临界区嵌套深度：仅最外层进入/退出才真正改 BASEPRI */
static volatile uint32_t ulCriticalNesting = 0u;

void vPortEnterCritical(void) {
  portDISABLE_INTERRUPTS();
  ulCriticalNesting++;
}

void vPortExitCritical(void) {
  if (ulCriticalNesting > 0u) {
    ulCriticalNesting--;
    if (ulCriticalNesting == 0u) {
      portENABLE_INTERRUPTS();
    }
  }
}

/* 配置内核时基：SysTick 周期中断驱动 os_tick() */
void vPortSetupTimerInterrupt(void) {
  /* SysTick_Config 内部会把优先级设成最低(15)，必须在它之后再覆盖，
   * 保证时基中断优先级与 BASEPRI 屏蔽阈值的关系符合预期 */
  SysTick_Config(SystemCoreClock / portTICK_RATE_HZ);
  NVIC_SetPriority(SysTick_IRQn, portSYS_TICK_PRIORITY);
}

/* SysTick 中断服务：强符号，覆盖 startup 里的 weak 默认处理 */
void SysTick_Handler(void) { os_tick(); }

/* 启动调度器（永不返回）：配异常优先级 → 开时基 → 预选首任务 → SVC 启动 */
int xPortStartScheduler(void) {
  __disable_irq(); /* 配置期间关全局中断 */

  NVIC_SetPriority(PendSV_IRQn, portPENDSV_PRIORITY);
  NVIC_SetPriority(SVCall_IRQn, portSVC_PRIORITY);
  vPortSetupTimerInterrupt();

  /* 预选第一个任务，并显式设好 PSP / CONTROL（线程模式使用 PSP） */
  os_schedule();
  __set_PSP((uint32_t)current_tcb->sp);
  __set_CONTROL(0x02);
  __ISB();

  __enable_irq();
  __asm volatile("svc 0"); /* 触发 SVC_Handler 恢复首帧 → 首个任务开跑 */

  return 0; /* 不会执行到这里 */
}
