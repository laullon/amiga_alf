/* KS1.3 Exec task: synchronous trackdisk calls belong to this task and its own
 * reply port. The UI never waits during autosave. One immutable 1 KiB snapshot
 * is shared at a time; the UI alone applies completion to live settings.
 */
#include "favourites_worker.h"
#include "../flashfloppy/cache_disk.h"
#include <exec/tasks.h>
#include <exec/ports.h>
#include <exec/memory.h>
#include <proto/exec.h>
enum { STARTING, IDLE, BUSY, DONE, UNAVAILABLE };
static volatile unsigned int state=UNAVAILABLE;
static struct Task task;
static struct IOStdReq boot_request;
static const struct alf_preferences_job *current;
static ULONG wake;
static int completed;
static void barrier(void) { __asm__ volatile ("" ::: "memory"); }
static void worker(void)
{
    struct MsgPort port;struct alf_cache_disk disk;struct alf_cache_io io;
    UBYTE *bytes=(UBYTE *)&port;
    for (unsigned int i=0;i<sizeof(port);i++) bytes[i]=0;
    LONG reply_bit=AllocSignal(-1),wake_bit=AllocSignal(-1);
    if (reply_bit<0 || wake_bit<0) { state=UNAVAILABLE;for (;;) Wait(0); }
    port.mp_Node.ln_Type=NT_MSGPORT;port.mp_Flags=PA_SIGNAL;
    port.mp_SigBit=(UBYTE)reply_bit;port.mp_SigTask=FindTask(0);
    port.mp_MsgList.lh_Head=(struct Node *)&port.mp_MsgList.lh_Tail;
    port.mp_MsgList.lh_Tail=0;
    port.mp_MsgList.lh_TailPred=(struct Node *)&port.mp_MsgList.lh_Head;
    boot_request.io_Message.mn_ReplyPort=&port;
    wake=1ul<<wake_bit;barrier();state=IDLE;
    for (;;) {
        Wait(wake);
        if (state!=BUSY) continue;
        barrier();
        completed=-1;
        if (!alf_cache_disk_open(&disk,&boot_request,0)) {
            alf_cache_disk_io(&disk,&io);
            completed=alf_preferences_write_job(current,&io);
            alf_cache_disk_close(&disk);
        }
        barrier();state=DONE;
    }
}
int alf_favourites_worker_start(struct IOStdReq *boot)
{
    UBYTE *stack=AllocMem(8192,MEMF_PUBLIC|MEMF_CLEAR);
    if (!stack) return -1;
    boot_request.io_Unit=boot->io_Unit;
    task.tc_Node.ln_Type=NT_TASK;task.tc_Node.ln_Pri=-1;
    task.tc_Node.ln_Name="A.L.F. favourites";
    task.tc_SPLower=stack;task.tc_SPUpper=stack+8192;task.tc_SPReg=stack+8192;
    task.tc_MemEntry.lh_Head=(struct Node *)&task.tc_MemEntry.lh_Tail;
    task.tc_MemEntry.lh_Tail=0;
    task.tc_MemEntry.lh_TailPred=(struct Node *)&task.tc_MemEntry.lh_Head;
    /* Task and stack live until reset, like the launcher. Exec owns scheduling;
     * this private reply port never delivers disk completions to the UI task. */
    state=STARTING;AddTask(&task,(APTR)worker,0);return 0;
}
int alf_favourites_worker_ready(void) { return state==IDLE; }
int alf_favourites_worker_submit(const struct alf_preferences_job *job)
{
    if (state!=IDLE) return 0;
    current=job;barrier();state=BUSY;Signal(&task,wake);return 1;
}
int alf_favourites_worker_poll(int *result)
{
    if (state==UNAVAILABLE) return -1;
    if (state!=DONE) return 0;
    barrier();*result=completed;state=IDLE;return 1;
}
