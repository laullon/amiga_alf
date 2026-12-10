/* Input.device callback: observe, never consume. Count Amiga modifiers
 * independently of their window delivery. Keep this handler
 * allocation-free, with no graphics/OS calls or model changes in input context.
 */
#include "keyboard.h"
#include <devices/input.h>
#include <devices/inputevent.h>
#include <exec/interrupts.h>
#include <proto/exec.h>
#include <proto/console.h>
struct Device *ConsoleDevice;
static struct IOStdReq console_request;
static volatile uint32_t sequence;
static struct IOStdReq input_request;
static struct Interrupt observer;
extern void alf_keyboard_handler(void);
struct InputEvent *alf_keyboard_events(struct InputEvent *events)
{
    for (struct InputEvent *event=events;event;event=event->ie_NextEvent) {
        if (event->ie_Class!=IECLASS_RAWKEY || (event->ie_Code!=0x66 && event->ie_Code!=0x67)) continue;
        UWORD other=event->ie_Code==0x66?IEQUALIFIER_RCOMMAND:IEQUALIFIER_LCOMMAND;
        if (!(event->ie_Qualifier&(IEQUALIFIER_REPEAT|IEQUALIFIER_CONTROL
                |IEQUALIFIER_LALT|IEQUALIFIER_RALT|other))) sequence++;
    }
    return events;
}
int alf_keyboard_start(struct IOStdReq *boot)
{
    int status=0;
    console_request.io_Message.mn_ReplyPort=boot->io_Message.mn_ReplyPort;
    console_request.io_Message.mn_Length=sizeof(console_request);
    if (OpenDevice((CONST_STRPTR)"console.device",(ULONG)-1,(struct IORequest *)&console_request,0)) status=-1;
    else ConsoleDevice=console_request.io_Device;
    input_request.io_Message.mn_ReplyPort=boot->io_Message.mn_ReplyPort;
    input_request.io_Message.mn_Length=sizeof(input_request);
    if (OpenDevice((CONST_STRPTR)"input.device",0,(struct IORequest *)&input_request,0)) return -1;
    observer.is_Node.ln_Type=NT_INTERRUPT;observer.is_Node.ln_Pri=100;
    observer.is_Node.ln_Name="A.L.F. Amiga key observer";
    observer.is_Code=alf_keyboard_handler;
    input_request.io_Command=IND_ADDHANDLER;input_request.io_Data=&observer;
    if (DoIO((struct IORequest *)&input_request)) {
        CloseDevice((struct IORequest *)&input_request);return -1;
    }
    /* Device, observer and code live until reset, like the boot launcher.
     * Sequence has one writer. UI keeps its own read cursor; no RMW race. */
    return status;
}
int alf_keyboard_character(unsigned int code,unsigned int qualifier,void *previous)
{
    if (!ConsoleDevice) return -1;
    struct InputEvent event={0};UBYTE text[8];
    event.ie_Class=IECLASS_RAWKEY;event.ie_Code=(UWORD)code;event.ie_Qualifier=(UWORD)qualifier;
    event.ie_EventAddress=previous;
    return RawKeyConvert(&event,(STRPTR)text,sizeof(text),0)==1?text[0]:-1;
}
uint32_t alf_keyboard_sequence(void) { return sequence; }
#ifdef ALF_UI_SMOKE
void alf_keyboard_test_event(unsigned int code,unsigned int qualifier)
{
    struct InputEvent event={0};
    event.ie_Class=IECLASS_RAWKEY;event.ie_Code=(UWORD)code;event.ie_Qualifier=(UWORD)qualifier;
    (void)alf_keyboard_events(&event);
}
#endif
