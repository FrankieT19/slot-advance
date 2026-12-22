"""Run the real Mini CRT/UI and bundled GB/GBC emulator in mGBA."""
from pathlib import Path
import argparse,ctypes as C,json,struct,subprocess
from test_preview import Emulator
from test_emulator import gb_rom
ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--core',type=Path,required=True);a=p.parse_args()
    work=ROOT/'work/everdrive-mini';sdk=Path('C:/devkitPro')
    symbols={line.split()[-1]:int(line.split()[0],16) for line in (work/'frontend-symbols.txt').read_text().splitlines() if len(line.split())==3}
    payload=bytearray((work/'frontend/menu.gba').read_bytes())
    def stub(name,code):
        address=symbols[name]
        offset=symbols['__iwram_lma']-0x08400000+address-0x03000000 if 0x03000000<=address<0x03008000 else address-0x08400000
        struct.pack_into('<'+'H'*len(code),payload,offset,*code)
    for name in ('cart_begin','f_mount','f_mkdir','rtc_read'):stub(name,[0x2000,0x4770])
    stub('f_open',[0x2004,0x4770]);stub('f_opendir',[0x2005,0x4770]);stub('SlotMini_Recover',[0x2001,0x4770])
    rom=bytearray(0x400000)+payload;rom[:0xc0]=payload[:0xc0]
    struct.pack_into('<II',rom,0xc0,0xe51ff004,0x08400000)
    test=work/'frontend-smoke.gba';test.write_bytes(rom)
    e=Emulator(a.core);e.load(test)
    def pointer(address):
        if 0x02000000<=address<0x02040000:return e.ewram[0]+address-0x02000000
        if 0x03000000<=address<0x03008000:return e.iwram[0]+address-0x03000000
        raise AssertionError(hex(address))
    def value(name):return C.c_uint.from_address(pointer(symbols[name])).value
    def clean():C.c_uint.from_address(pointer(symbols['slot_config_dirty'])).value=0
    try:
        e.run(180)
        assert value('slot_count')==0 and value('slot_vblanks')>60
        assert value('slot_chunky_font')==1 and len(set(e.frame.tobytes()))>3
        e.press(3,12)
        for _ in range(7):e.press(5,4)
        e.press(8,12);assert value('slot_chunky_font')==0
        e.press(8,12);assert value('slot_chunky_font')==1
        e.press(5,4);e.press(8,12);assert value('slot_show_titles')==1
        settings=e.frame.tobytes();clean();e.press(0,12)
        assert e.frame.tobytes()!=settings
    finally:e.close()
    emulator=work/'emulator/SLOTGB.GBA'
    output=subprocess.check_output([str(sdk/'devkitARM/bin/arm-none-eabi-nm.exe'),'-n',str(work/'emulator/jagoomba.elf')],text=True)
    symbols={line.split()[-1]:int(line.split()[0],16) for line in output.splitlines() if len(line.split())==3}
    for color in (False,True):
        game=work/('runtime-gbc.gba' if color else 'runtime-gb.gba');game.write_bytes(emulator.read_bytes()+gb_rom(color))
        e=Emulator(a.core);e.load(game)
        try:
            e.run(180)
            counter=lambda:C.c_ubyte.from_address(pointer(symbols['XGB_RAM'])).value
            assert counter()==1,('GB/GBC CPU did not initialise battery RAM',color)
            assert C.c_ubyte.from_address(pointer(symbols['auto_border'])).value==0
            assert not C.c_ubyte.from_address(pointer(symbols['ui_border_visible'])).value&2
            for _ in range(2):
                e.keys={10,11};e.run(6);e.keys=set();e.run(20)
                assert value('main_ui_selection')!=0xffffffff
                e.press(0,12)
                assert value('main_ui_selection')==0xffffffff
                assert counter()==1,('closing menu restarted or froze the game',color)
            assert e.lib.retro_get_memory_size(0)==32768,('emulator SRAM differs from Mini save size',e.lib.retro_get_memory_size(0))
        finally:e.close()
    report={'status':'pass','frontend':'Real 08400000 CRT, VBlank, empty shelf, Chunky default, both fonts, title toggle and settings return; SD/RTC are stubbed.',
            'emulator':'Bundled Jagoomba runs self-authored battery-save GB and GBC cartridges; L+R menu opens twice and B resumes; borders disabled; SRAM is 32768 bytes.',
            'physical_io_tested':False}
    (work/'runtime-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
