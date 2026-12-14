/*
    Copyright (C) 2015-2026, The AROS Development Team. All rights reserved.

    BCM27xx SoC-common platform support for AArch64.

    Code shared between the legacy interrupt controller Pis
    (bcm2708/2836/2837) and the GIC based Pi 4 and 5: mailbox FIQ/IPI
    handling, the system timer counter, the activity LED, the PL011 debug
    serial port and the PM watchdog reset.
*/

#include <aros/types/spinlock_s.h>
#include <aros/kernel.h>

#include "kernel_base.h"

#include <proto/kernel.h>
#include <proto/exec.h>

#include <inttypes.h>

#include "kernel_intern.h"
#include "kernel_debug.h"
#include "of_intern.h"
#include "kernel_cpu.h"
#include "tls.h"
#include "io.h"

#include "exec_platform.h"

#include "bcm27xx.h"
#include "gentimer.h"

#define ARM_PERIIOBASE ((IPTR)__arm_arosintern.ARMI_PeripheralBase)
#include <hardware/bcm2708.h>
#include <hardware/pl011uart.h>

#undef D
#define D(x) x
#define DFIQ(x)

#if defined(__AROSEXEC_SMP__)
extern void handle_ipi(uint32_t, uint32_t);

struct cpu_ipidata
{
    uint32_t    ipi_data[4];
};

static struct cpu_ipidata *bcm27xx_cpuipid[4] = { 0, 0, 0, 0 };

/* Per-core scheduler heartbeat: the system timer only reaches core 0, so
 * every core arms its own CNTP as an FIQ, from the target core. */
#define CNTP_CTL_ENABLE         (1 << 0)
#define CNTP_CTL_IMASK          (1 << 1)

#define BCM2836_TIMER_CNTPNS_FIQ (1 << 5)       /* TIMER_INT_CTRLx: route CNTPNS as FIQ */
#define BCM2836_FIQ_CNTPNS       (1 << 1)       /* FIQ_PENDx: CNTPNS pending */

/* CNTP reload value (counter ticks per heartbeat). Same on every core. */
static uint32_t bcm27xx_cntp_interval = 0;

static inline uint32_t bcm27xx_cntfrq_get(void)
{
    uint64_t v;
    asm volatile ("mrs %0, cntfrq_el0" : "=r"(v));
    return (uint32_t)v;
}

static inline uint32_t bcm27xx_cntpct_get(void)
{
    uint64_t v;
    asm volatile ("mrs %0, cntpct_el0" : "=r"(v));
    return (uint32_t)v;
}

/* CNTFRQ is not always true (QEMU reports 19.2MHz while counting at
 * 1MHz), so measure against the system timer and fall back to it. */
static uint32_t bcm27xx_cntp_measure(void)
{
    const uint32_t window = 10000;      /* microseconds */
    uint32_t s0, c0, c1;

    s0 = rd32le(SYSTIMER_CLO);
    c0 = bcm27xx_cntpct_get();
    while ((rd32le(SYSTIMER_CLO) - s0) < window)
        ;
    c1 = bcm27xx_cntpct_get();

    return (c1 - c0) * (1000000 / window);
}

static inline void bcm27xx_cntp_tval_set(uint32_t v)
{
    asm volatile ("msr cntp_tval_el0, %0" :: "r"((uint64_t)v));
}

static inline void bcm27xx_cntp_ctl_set(uint32_t v)
{
    asm volatile ("msr cntp_ctl_el0, %0" :: "r"((uint64_t)v));
}

static void bcm27xx_cntp_tick(void)
{
    /* Rearm for the next tick - writing TVAL clears the pending condition */
    bcm27xx_cntp_tval_set(bcm27xx_cntp_interval);

    gentimer_sched_tick();
}

void bcm27xx_init_cntp_timer(void)
{
    int cpunum = GetCPUNumber();

    if (!bcm27xx_cntp_interval)
    {
        uint32_t hz = bcm27xx_cntp_measure();

        /* Sanity-bound the measurement before trusting it over CNTFRQ. */
        if (hz < 100000 || hz > 100000000)
            hz = bcm27xx_cntfrq_get();

        bcm27xx_cntp_interval = hz / 50;
    }

    /* Route this core's non-secure physical timer interrupt as an FIQ */
    wr32le(BCM2836_TIMER_INT_CTRL0 + (0x4 * cpunum), BCM2836_TIMER_CNTPNS_FIQ);

    /* Arm: fire one interval from now, enabled and unmasked */
    bcm27xx_cntp_tval_set(bcm27xx_cntp_interval);
    bcm27xx_cntp_ctl_set(CNTP_CTL_ENABLE);
}
#endif

void bcm27xx_init(APTR _kernelBase, APTR _sysBase)
{
#if defined(__AROSEXEC_SMP__)
    /* Run the generic timer off the crystal so CNTPCT matches CNTFRQ;
     * firmware leaves the prescaler at 1MHz. BCM2836_* is Pi 2/3 only. */
    if (__arm_arosintern.ARMI_PeripheralBase == (APTR)BCM2836_PERIPHYSBASE)
    {
        wr32le(BCM2836_CTRL, 0);
        wr32le(BCM2836_PRESCALER, 0x80000000);
    }
#endif

    krnStartCPUs(_kernelBase, _sysBase);
}

void bcm27xx_init_cpu(APTR _kernelBase, APTR _sysBase)
{
    struct ExecBase *SysBase = (struct ExecBase *)_sysBase;
    struct KernelBase *KernelBase = (struct KernelBase *)_kernelBase;
    (void)SysBase;
#if defined(__AROSEXEC_SMP__)
    tls_t   *__tls = TLS_PTR_GET();
#endif
    int cpunum = GetCPUNumber();

    D(bug("[Kernel:BCM27xx] %s(#%02d)\n", __PRETTY_FUNCTION__, cpunum));

    /* SCHEDQUANTUM_SET writes per-CPU TLS, so PrepareExecBase's single
     * call leaves the secondaries without a quantum. */
    SCHEDQUANTUM_SET(SCHEDQUANTUM_VALUE);
    SCHEDELAPSED_SET(SCHEDQUANTUM_VALUE);

    /* Clear all pending FIQ sources on mailboxes */
    wr32le(BCM2836_MAILBOX0_CLR0 + (16 * cpunum), 0xffffffff);
    wr32le(BCM2836_MAILBOX1_CLR0 + (16 * cpunum), 0xffffffff);
    wr32le(BCM2836_MAILBOX2_CLR0 + (16 * cpunum), 0xffffffff);
    wr32le(BCM2836_MAILBOX3_CLR0 + (16 * cpunum), 0xffffffff);

#if defined(__AROSEXEC_SMP__)
    bcm27xx_cpuipid[cpunum] = (struct cpu_ipidata *)((uintptr_t)__tls + sizeof(tls_t));
    D(bug("[Kernel:BCM27xx] %s: CPU #%02d IPI data @ 0x%p\n", __PRETTY_FUNCTION__, cpunum, bcm27xx_cpuipid[cpunum]));

    /* FIQ on all 4 mailboxes: senders index by source CPU, so enabling
     * only mailbox 0 drops every IPI from CPU 1-3. */
    wr32le(BCM2836_MAILBOX_INT_CTRL0 + (0x4 * cpunum), 0xf0);
#endif
}

uint64_t bcm27xx_get_time(void)
{
    uint32_t hi, lo;

    /* 64-bit 1MHz counter split over CHI:CLO - re-read CHI to close the
     * carry window (CLO alone wraps every ~71min). */
    do
    {
        hi = rd32le(SYSTIMER_CHI);
        lo = rd32le(SYSTIMER_CLO);
    } while (rd32le(SYSTIMER_CHI) != hi);

    return ((uint64_t)hi << 32) | lo;
}

void bcm27xx_send_ipi(uint32_t ipi, uint32_t ipi_data, uint32_t cpumask)
{
    int cpu;
#if defined(__AROSEXEC_SMP__)
    /* Index by source CPU so (sender, target) pairs never OR-collide in
     * the SET register. Same-sender coalescing is lossless: the messages
     * are bit flags. Disable() keeps a Signal from re-entering. */
    int mbno = GetCPUNumber();
    Disable();
#endif

    for (cpu = 0; cpu < 4; cpu++)
    {
#if defined(__AROSEXEC_SMP__)
        if ((cpumask & (1 << cpu)) && bcm27xx_cpuipid[cpu])
        {
            bcm27xx_cpuipid[cpu]->ipi_data[mbno] = ipi_data;
            dsb();
            wr32le(BCM2836_MAILBOX0_SET0 + 4 * mbno + (0x10 * cpu), ipi);
        }
#endif
    }

#if defined(__AROSEXEC_SMP__)
    Enable();
#endif
}

void bcm27xx_fiq_process()
{
    int cpunum = GetCPUNumber();
    uint32_t fiq, fiq_data;
    int mbno;

    DFIQ(bug("[Kernel:BCM27xx] %s(%d)\n", __PRETTY_FUNCTION__, cpunum));

    fiq = rd32le(BCM2836_FIQ_PEND0 + (0x4 * cpunum));

    DFIQ(bug("[Kernel:BCM27xx] %s: CPU #%02d FIQ %x\n", __PRETTY_FUNCTION__, cpunum, fiq));

    if (fiq)
    {
#if defined(__AROSEXEC_SMP__)
        /* Per-core scheduler heartbeat (CNTP) - expire the local quantum */
        if (fiq & BCM2836_FIQ_CNTPNS)
            bcm27xx_cntp_tick();
#endif
        for (mbno = 0; mbno < 4; mbno++)
        {
            if (fiq & (0x10 << mbno))
            {
                fiq_data = rd32le(BCM2836_MAILBOX0_CLR0 + 4 * mbno + (16 * cpunum));
                DFIQ(bug("[Kernel:BCM27xx] %s: Mailbox%d: FIQ Data %08x\n", __PRETTY_FUNCTION__, mbno, fiq_data));
                /* Ack before handling: an IPI sent meanwhile must raise a new FIQ */
                wr32le(BCM2836_MAILBOX0_CLR0 + 4 * mbno + (16 * cpunum), fiq_data);
#if defined(__AROSEXEC_SMP__)
                /* Pairs with the sender's dsb. */
                dsb();
                if (bcm27xx_cpuipid[cpunum])
                    handle_ipi(fiq_data, bcm27xx_cpuipid[cpunum]->ipi_data[mbno]);
#endif
            }
        }
    }
}

/*
 * Which pin carries which light is board wiring, and the tree spells it out:
 * /leds/led-pwr and /leds/led-act each hold a gpios triple of (controller
 * phandle, pin, flags). A Pi 2 puts PWR on GPIO 35, a Pi 400 on 42. The
 * Pi 3B and 4B hand theirs to firmware controllers (expgpio, virtgpio) this
 * code cannot reach - those keep the state firmware left, which for the
 * power light is lit. Fixed pin numbers used to be right for one board and
 * a stray write to somebody else's GPIO on the rest.
 */
static struct
{
    int pin;                    /* < 0: not ours to drive */
    int active_low;
} bcm27xx_led[2] = { { -2, 0 }, { -2, 0 } };    /* -2: not looked up yet */

static int bcm27xx_led_on_soc(const char *name)
{
    return name && name[0] == 'g' && name[1] == 'p' && name[2] == 'i' &&
           name[3] == 'o' && (name[4] == '@' || name[4] == 0);
}

static void bcm27xx_led_query(int LED)
{
    void *node = dt_find_node((LED == ARM_LED_ACTIVITY) ? "/leds/led-act"
                                                        : "/leds/led-pwr");
    void *gprop = node ? dt_find_property(node, "gpios") : NULL;
    void *sprop = node ? dt_find_property(node, "status") : NULL;
    uint32_t *cells;
    of_node_t *ctrl;

    bcm27xx_led[LED].pin = -1;

    if (!gprop || dt_get_prop_len(gprop) < 8)
        return;

    /* A node for a light the board does not have is marked disabled */
    if (sprop && ((char *)dt_get_prop_value(sprop))[0] == 'd')
        return;

    cells = dt_get_prop_value(gprop);
    ctrl = dt_find_node_by_phandle(AROS_BE2LONG(cells[0]));
    if (!ctrl || !bcm27xx_led_on_soc(ctrl->on_name))
        return;

    bcm27xx_led[LED].pin = AROS_BE2LONG(cells[1]);
    bcm27xx_led[LED].active_low = (dt_get_prop_len(gprop) >= 12) &&
                                  (AROS_BE2LONG(cells[2]) & 1);
}

void bcm27xx_toggle_led(int LED, int state)
{
    int pin, lit;

    if (LED != ARM_LED_POWER && LED != ARM_LED_ACTIVITY)
        return;

    if (bcm27xx_led[LED].pin == -2)
        bcm27xx_led_query(LED);

    if ((pin = bcm27xx_led[LED].pin) < 0)
        return;

    lit = (state == ARM_LED_ON) != (bcm27xx_led[LED].active_low != 0);

    wr32le((lit ? GPSET0 : GPCLR0) + 4 * (pin / 32), 1 << (pin % 32));
}

/* The debug UART the bootstrap printed through (KRN_DebugUartBase). On a
   Pi 3 whose PL011 belongs to the Bluetooth radio that is the AUX mini-UART:
   data at +0x00, line status at +0x14 (bit 0 data ready, bit 5 transmitter
   empty). Everything else keeps using the PL011. */
extern uintptr_t krn_dbg_uart;
#define SER_MINI        ((krn_dbg_uart & 0xfff) == 0x040)
#define MINI_IO         (krn_dbg_uart + 0x00)
#define MINI_LSR        (krn_dbg_uart + 0x14)

static inline void bcm27xx_ser_waitout()
{
    if (SER_MINI)
    {
        unsigned int timeout = 100000;
        while (timeout-- && !(rd32le(MINI_LSR) & (1 << 5)))
            ;
        return;
    }
    while (1)
    {
        if ((rd32le(PL011_0_BASE + PL011_FR) & PL011_FR_TXFF) == 0) break;
    }
}

static inline void bcm27xx_ser_write(uint8_t chr)
{
    if (SER_MINI)
        wr32le(MINI_IO, chr);
    else
        wr32le(PL011_0_BASE + PL011_DR, chr);
}

void bcm27xx_ser_putc(uint8_t chr)
{
    bcm27xx_ser_waitout();

    if (chr == '\n')
    {
        bcm27xx_ser_write('\r');
        bcm27xx_ser_waitout();
    }
    bcm27xx_ser_write(chr);
}

int bcm27xx_ser_getc(void)
{
    if (SER_MINI)
        return (rd32le(MINI_LSR) & 1) ? (int)(rd32le(MINI_IO) & 0xff) : -1;
    if ((rd32le(PL011_0_BASE + PL011_FR) & PL011_FR_RXFE) == 0)
        return (int)rd32le(PL011_0_BASE + PL011_DR);

    return -1;
}

/* PM watchdog block: BCM2712 has it at /soc/watchdog@7d200000 */
static uintptr_t bcm27xx_pm_base(void)
{
    uintptr_t base = (uintptr_t)__arm_arosintern.ARMI_PeripheralBase;

    return base + ((__arm_arosintern.ARMI_Platform == 0x2712) ? 0x1200000 : 0x100000);
}

/* Full chip reset through the BCM283x PM watchdog */
void bcm27xx_reset(void)
{
    uintptr_t pm = bcm27xx_pm_base();
    uint32_t rstc = rd32le(pm + 0x1c);          /* PM_RSTC */

    wr32le(pm + 0x24, 0x5a000000 | 10);         /* PM_WDOG: short timeout */
    wr32le(pm + 0x1c, 0x5a000000 | (rstc & ~0x30) | 0x20); /* full reset */
    for (;;)
        asm volatile("wfe");
}

/*
 * The same reset, but with the boot partition set to 63 first: the
 * firmware reads that as "do not boot" and drops the board into its
 * low-power state instead. The partition number lives in the even bits
 * of PM_RSTS, so 63 is 0x555.
 */
void bcm27xx_poweroff(void)
{
    uintptr_t pm = bcm27xx_pm_base();
    uint32_t rsts = rd32le(pm + 0x20);          /* PM_RSTS */

    rsts &= ~0xfffffaaa;
    wr32le(pm + 0x20, 0x5a000000 | rsts | 0x555);

    bcm27xx_reset();
}
