"""Execute the compiled Mini bridge, native registry writer and RAM handoff.

Requires Unicorn 2.x. Only SD/file calls and DMA hardware are simulated;
the production ARM/Thumb instructions, stack restoration and native CRC run.
"""
from pathlib import Path
import argparse,hashlib,json,struct,sys,zlib
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/mini-test-deps'))
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE,UC_HOOK_MEM_WRITE
from unicorn.arm_const import *
from mini_native import patch,STOCK_SHA256,STUB,LIMIT,CALL,BROWSER,branch

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--stock-menu',type=Path,required=True);a=p.parse_args()
    work=ROOT/'work/everdrive-mini';stock=a.stock_menu.read_bytes()
    payload=(work/'frontend-native/menu.gba').read_bytes();stub=(work/'bridge/stub.bin').read_bytes()
    assert hashlib.sha256(stock).hexdigest()==STOCK_SHA256 and len(payload)%512==0
    assert len(stub)<=LIMIT-STUB
    menu=patch(stock,stub);allowed=set(range(CALL,CALL+4))|set(range(STUB,STUB+len(stub)))
    assert len(menu)==len(stock)==0x20000
    assert all(x==y or i in allowed for i,(x,y) in enumerate(zip(stock,menu)))
    assert menu[CALL:CALL+4]==branch(CALL,STUB)
    def symbols(path):return {x.split()[-1]:int(x.split()[0],16) for x in path.read_text().splitlines() if len(x.split())==3}
    names=symbols(work/'frontend-native-symbols.txt');bridge=symbols(work/'bridge-symbols.txt')
    cases=[];frontend=0x08400000;mailbox=0x08c61000;register=0x02025000;stop=0x0203f800
    original=bytes((i*13+37)&255 for i in range(0x40000))
    original_i=bytes((i*7+21)&255 for i in range(0x8000))
    gprs=[UC_ARM_REG_R4,UC_ARM_REG_R5,UC_ARM_REG_R6,UC_ARM_REG_R7,UC_ARM_REG_R8,UC_ARM_REG_R9,UC_ARM_REG_R10,UC_ARM_REG_R11]
    def case(action=1,save=0,rtc=0,emu=0,failure=None,held_b=False):
        nonlocal cases
        u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
        for address,size in [(0x02000000,0x40000),(0x03000000,0x8000),(0x04000000,0x1000),(0x05000000,0x1000),(0x06000000,0x20000),(0x08000000,0x2000000)]:u.mem_map(address,size)
        u.mem_write(0x02000000,original);u.mem_write(0x02000000,menu)
        u.mem_write(0x03000000,original_i);u.mem_write(0x08000000,menu)
        def w32(addr,n):u.mem_write(addr,struct.pack('<I',n))
        def w16(addr,n):u.mem_write(addr,struct.pack('<H',n))
        def rd32(addr):return struct.unpack('<I',u.mem_read(addr,4))[0]
        def text(addr):return bytes(u.mem_read(addr,512)).split(b'\0')[0].decode('ascii')
        w32(0x0300006c,register);u.mem_write(register,b'\0'*368)
        w16(0x04000130,0x03fd if held_b else 0x03ff)
        w16(0x04000208,1);w16(0x04000200,0x123);w16(0x04000004,0x28)
        w16(0x04000204,0x4317);w16(0x04000000,0x1140)
        w32(0x04000008,0x12345678);w32(0x0400000c,0x98765432)
        u.mem_write(0x06000000,original[:0x18000]);u.mem_write(0x05000000,original_i[:0x400])
        initial_regs={r:0xa0a00000+n for n,r in enumerate(gprs)}
        for r,n in initial_regs.items():u.reg_write(r,n)
        u.reg_write(UC_ARM_REG_CPSR,0x3f);u.reg_write(UC_ARM_REG_SP,0x03007d00);u.reg_write(UC_ARM_REG_LR,stop|1)
        calls=[];state={'front':False,'stop':None,'file':None,'error':False};writes={};dma_clear=[]
        def ret(n=0):u.reg_write(UC_ARM_REG_R0,n);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
        def dma(uc,access,address,size,value,unused):
            if address==0x040000dc and size==4 and value&0x80000000:
                count=value&0xffff;count=count or 0x10000;unit=4 if value&0x04000000 else 2
                source=rd32(0x040000d4);destination=rd32(0x040000d8)
                uc.mem_write(destination,bytes(uc.mem_read(source,count*unit)));dma_clear.append(value&0x7fffffff)
        def code(uc,address,size,unused):
            if dma_clear:w32(0x040000dc,dma_clear.pop())
            if address==frontend:state['front']=True;uc.emu_stop();return
            if address==stop:state['stop']='return';uc.emu_stop();return
            if address==bridge['show']:
                state['error']=True;calls.append(('error',text(uc.reg_read(UC_ARM_REG_R0))));ret();return
            off=address-0x02000000
            if off==0x35d8:
                path=text(uc.reg_read(UC_ARM_REG_R0));mode=uc.reg_read(UC_ARM_REG_R1);state['file']=path
                calls.append(('open',path,mode));ret(9 if failure=='registry' and mode==18 else 4 if failure=='open' and mode==1 else 0)
            elif off==0x373c:ret(len(payload)-512 if failure=='size' else len(payload))
            elif off==0x3630:
                dest=uc.reg_read(UC_ARM_REG_R0);length=uc.reg_read(UC_ARM_REG_R1)
                assert length==len(payload);uc.mem_write(dest,payload)
                if failure=='magic':w32(dest+0xac,0)
                calls.append(('read',dest,length));ret(3 if failure=='read' else 0)
            elif off==0x361c:calls.append(('close',));ret(3 if failure=='close' else 0)
            elif off==0x1f7c:calls.append(('stop-sd',));ret(3 if failure=='stop-sd' else 0)
            elif off==0x3410:calls.append(('remount',));ret(3 if failure=='mount' else 0)
            elif off==0x252c:
                calls.append(('select',text(uc.reg_read(UC_ARM_REG_R0))))
                w32(register+0x168,0);uc.mem_write(register+0x15d,bytes([2,0,emu]));ret(3 if failure=='select' else 0)
            elif off==0x36e0:
                data=bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_R0),uc.reg_read(UC_ARM_REG_R1)))
                writes[state['file']]=data;calls.append(('write',state['file'],len(data)));ret()
            elif off==0x2764:
                calls.append(('start',));state['stop']='launch';uc.emu_stop()
            elif off==BROWSER:
                calls.append(('browser',));state['stop']='browser';uc.emu_stop()
        u.hook_add(UC_HOOK_CODE,code);u.hook_add(UC_HOOK_MEM_WRITE,dma)
        u.emu_start(0x02000000+STUB|1,0,count=1000000)
        early=failure in ('open','size','magic','read','close','stop-sd') or held_b
        if early:
            assert not state['front'] and state['stop']=='browser' and not any(c[0]=='start' for c in calls)
        else:
            assert state['front'] and u.reg_read(UC_ARM_REG_SP)!=0
            saved=bytes(u.mem_read(0x08c00000,0x40000));saved_i=bytes(u.mem_read(0x08c40000,0x8000))
            assert saved==bytes(u.mem_read(0x02000000,0x40000)) and saved_i==bytes(u.mem_read(0x03000000,0x8000))
            # The real CRT/frontend may overwrite every byte of RAM, registers
            # and display state. Return must not depend on any of those bytes.
            u.mem_write(0x02000000,b'\xa5'*0x40000);u.mem_write(0x03000000,b'\x5a'*0x8000)
            u.mem_write(0x06000000,b'\xa6'*0x18000);u.mem_write(0x05000000,b'\x6a'*0x400)
            path=b'/Games/GBC/Test.gbc' if emu else b'/Games/GBA/Test.gba'
            u.mem_write(mailbox,path.ljust(256,b'\0')+struct.pack('<H',save|(rtc<<8)))
            u.reg_write(UC_ARM_REG_CPSR,0x1f);u.reg_write(UC_ARM_REG_SP,0x03007f00)
            for r in gprs:u.reg_write(r,0xdeadbeef)
            u.reg_write(UC_ARM_REG_R0,action)
            u.emu_start(names['SlotMini_Return'],0,count=1000000)
            assert bytes(u.mem_read(0x02010000,0x10000))==saved[0x10000:0x20000]
            assert bytes(u.mem_read(0x03000100,0x100))==saved_i[0x100:0x200]
            assert bytes(u.mem_read(0x06000000,0x18000))==original[:0x18000]
            assert bytes(u.mem_read(0x05000000,0x400))==original_i[:0x400]
            assert rd32(0x04000008)==0x12345678 and rd32(0x0400000c)==0x98765432
            assert struct.unpack('<H',u.mem_read(0x04000204,2))[0]==0x4317
            if failure in ('mount','select','registry') or action==2:
                assert state['stop']=='browser' and not any(c[0]=='start' for c in calls)
            else:
                assert state['stop']=='launch' and ('select',path.decode()) in calls
                reg=bytes(u.mem_read(register,368))
                assert reg[0x15d]==(2 if emu or not save else 0 if save==5 else save)
                assert reg[0x15e]==(1 if not emu and rtc==1 else 0)
                if not emu and (save or rtc):
                    record=writes['GBASYS/sys/registery.dat'];assert len(record)==368
                    assert struct.unpack_from('<I',record,0x16c)[0]==zlib.crc32(record[:0x16c])
                assert all(n=='GBASYS/sys/registery.dat' for n in writes),'Bridge wrote a game save itself'
        cases.append({'action':action,'save':save,'rtc':rtc,'emulated':bool(emu),'failure':failure,'held_b':held_b,'passed':True})
    case(held_b=True)
    for failure in ('open','size','magic','read','close','stop-sd','mount','select','registry'):
        case(save=2,rtc=1,failure=failure)
    case(action=2)
    for save in range(6):
        for rtc in range(3):case(save=save,rtc=rtc)
    case(save=4,rtc=1,emu=1)
    for bad in (stock[:-1],stock+b'\0',bytes(len(stock))):
        try:patch(bad,stub);raise AssertionError('Invalid native OS accepted')
        except ValueError:pass
    report={'status':'pass','cases':len(cases),'results':cases,'native_registry_crc_executed':True,'actual_production_assembly':True,
            'scope':'Real compiled bridge, frontend-resident snapshot and ROM return code; real Mini OS registry writer and CRC. Entire RAM/display state deliberately overwritten before return. SD and DMA hardware simulated.','physical_hardware_tested':False}
    (work/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='results'},indent=2))
if __name__=='__main__':main()
