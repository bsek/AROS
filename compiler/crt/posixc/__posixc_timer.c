

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <exec/types.h>
#include <devices/timer.h>
#include <aros/symbolsets.h>
#include <aros/debug.h>

#include <time.h>
#include <errno.h>
#include <string.h>

#include "__posixc_intbase.h"

void __init_timerbase(struct PosixCIntBase *PosixCBase)
{
    memset( &PosixCBase->timerPort, 0, sizeof( PosixCBase->timerPort ) );
    PosixCBase->timerPort.mp_Node.ln_Type   = NT_MSGPORT;
    PosixCBase->timerPort.mp_Flags          = PA_IGNORE;
    PosixCBase->timerPort.mp_SigTask        = FindTask(NULL);
    NEWLIST(&PosixCBase->timerPort.mp_MsgList);

    PosixCBase->timerReq.tr_node.io_Message.mn_Node.ln_Type    = NT_MESSAGE;
    PosixCBase->timerReq.tr_node.io_Message.mn_Node.ln_Pri     = 0;
    PosixCBase->timerReq.tr_node.io_Message.mn_Node.ln_Name    = NULL;
    PosixCBase->timerReq.tr_node.io_Message.mn_ReplyPort       = &PosixCBase->timerPort;
    PosixCBase->timerReq.tr_node.io_Message.mn_Length          = sizeof (PosixCBase->timerReq);

    if
    (
        OpenDevice
        (
            "timer.device",
            UNIT_VBLANK,
            (struct IORequest *)&PosixCBase->timerReq,
            0
        )
        ==
        0
    )
    {
        PosixCBase->timerBase = (struct Device *)PosixCBase->timerReq.tr_node.io_Device;
    }
}

static void __exit_timerbase(struct PosixCIntBase *PosixCBase)
{
    if (PosixCBase->timerBase != NULL)
    {
        CloseDevice((struct IORequest *)&PosixCBase->timerReq);
        PosixCBase->timerBase = NULL;
    }
}

ADD2CLOSELIB(__exit_timerbase, 0);

/* A UNIT_MICROHZ request opened once for the library; each delay sends a
   copy of it, so no call opens timer.device or allocates memory. */
static struct timerequest __posixc_delayreq;
static BOOL __posixc_delayopen;

static int __init_delayreq(struct PosixCIntBase *PosixCBase)
{
    __posixc_delayreq.tr_node.io_Message.mn_Length = sizeof(__posixc_delayreq);
    __posixc_delayopen = OpenDevice("timer.device", UNIT_MICROHZ,
                                    (struct IORequest *)&__posixc_delayreq, 0) == 0;
    return TRUE;
}

static void __exit_delayreq(struct PosixCIntBase *PosixCBase)
{
    if (__posixc_delayopen)
    {
        CloseDevice((struct IORequest *)&__posixc_delayreq);
        __posixc_delayopen = FALSE;
    }
}

ADD2INITLIB(__init_delayreq, 0);
ADD2EXPUNGELIB(__exit_delayreq, 0);

int __posixc_delay(ULONG secs, ULONG micro)
{
    struct MsgPort port;
    struct timerequest req;
    BYTE sig;

    if (!__posixc_delayopen || (sig = AllocSignal(-1)) == -1)
        return -1;

    /* zeroed, which also leaves the SMP spinlock unlocked */
    memset(&port, 0, sizeof(port));
    port.mp_Node.ln_Type = NT_MSGPORT;
    port.mp_Flags        = PA_SIGNAL;
    port.mp_SigBit       = sig;
    port.mp_SigTask      = FindTask(NULL);
    NEWLIST(&port.mp_MsgList);

    req = __posixc_delayreq;
    req.tr_node.io_Message.mn_ReplyPort = &port;
    req.tr_node.io_Command              = TR_ADDREQUEST;
    req.tr_time.tv_secs                 = secs;
    req.tr_time.tv_micro                = micro;
    DoIO((struct IORequest *)&req);

    FreeSignal(sig);
    return 0;
}
