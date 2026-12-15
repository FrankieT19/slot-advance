/* Executed from the cartridge's on-chip MICC window, never from game RAM.
   CPU stores to mapped cartridge ROM are not a persistent state interface.
   Use the MCU FCI protocol for transitions, and its millisecond clock for holds. */
typedef unsigned U;
typedef unsigned short H;
typedef unsigned char B;
static volatile H *const ed=(volatile H*)0x08000080;
#ifdef SLOT_ED_IRQ_TEST
extern H SlotEd_TestRead(U reg);
extern void SlotEd_TestWrite(U reg,H value);
extern U SlotEd_TestConfig(U index);
extern U SlotEd_TestKeys(void);
#define READ(reg) SlotEd_TestRead(reg)
#define WRITE(reg,value) SlotEd_TestWrite(reg,value)
#define CONFIG(index) SlotEd_TestConfig(index)
#define KEYS(io) SlotEd_TestKeys()
#else
#define READ(reg) ed[reg]
#define WRITE(reg,value) (ed[reg]=(value))
#define CONFIG(index) (((const volatile U*)0x08061020)[index])
#define KEYS(io) (~*(volatile H*)((io)+0x130)&1023)
#endif
static const B write_command[]={0x2b,0xd4,0x33,0xcc,0x10,
    0,0,0,0,0x20,0x10,0x06,0x04,4,0,0,0,0x10,0x13,0,0,0};
static __attribute__((noinline)) void commit(U state)
{
    U i;H a,b;
    for(i=0;i<sizeof(write_command);i++)WRITE(0,write_command[i]);
    for(i=0;i<4;i++)WRITE(0,(state>>(i*8))&255);
    do{a=READ(2);b=READ(2);}while((a&1) && a!=b);
}
U SlotEd_IrqControl(U io)
{
    U held=KEYS(io),hold,menu,state,next,action=0;
    WRITE(7,0xad);
    state=CONFIG(0);next=state;hold=CONFIG(3);menu=CONFIG(4);
    if((state&3)>=2){if(!(held&(hold|menu)))next=0;}
    else if((held&menu)==menu){next=2;action=1;}
    else if(!(held&hold))next=0;
    else{
        U clock=0,i;WRITE(3,0);
        for(i=0;i<4;i++)clock|=(U)READ(3)<<(i*8);
        if(!state)next=(clock<<2)|1;
        else if(((clock-(state>>2))&0x3fffffff)>=3000){next=3;action=2;}
    }
    if(next!=state)commit(next);
    WRITE(7,0xae);
    return action;
}
