"""Build the corrected local Mini test, preserving its native boot/save loader."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,subprocess,zipfile
from mini_native import patch,STUB,LIMIT
ROOT=Path(__file__).resolve().parents[1]

def build(sdk,work,output,stock):
    platform=ROOT/'platform/everdrive-mini';binary=sdk/'devkitARM/bin';gcc=binary/'arm-none-eabi-gcc.exe'
    work.mkdir(parents=True,exist_ok=True)
    def run(command,log):
        result=subprocess.run([str(x) for x in command],capture_output=True,text=True)
        (work/log).write_text(result.stdout+result.stderr,encoding='utf-8')
        if result.returncode:raise RuntimeError(log+': '+result.stdout+result.stderr)
        return result.stdout
    part=work/'frontend-native';part.mkdir(exist_ok=True)
    fat=part/'fatfs';shutil.copytree(ROOT/'kernels/omega/source/ff15',fat,dirs_exist_ok=True)
    config=(fat/'ffconf.h').read_text()
    for name,value in {'FF_USE_FASTSEEK':1,'FF_PRINT_LLI':0,'FF_PRINT_FLOAT':0,'FF_FS_NORTC':1}.items():
        config=re.sub(r'(#define\s+'+name+r'\s+)\d+',lambda m:m[1]+str(value),config)
    (fat/'ffconf.h').write_text(config)
    flags=['-Os','-g','-mcpu=arm7tdmi','-mthumb','-mthumb-interwork','-ffunction-sections','-fdata-sections',
           '-Wall','-Wextra','-Wno-pointer-sign','-Wno-unused-function','-Wno-unused-variable','-Wno-sign-compare',
           '-I'+str(part),'-I'+str(platform),'-I'+str(ROOT/'common'),'-I'+str(sdk/'libgba/include')]
    sources=[platform/'main.c',platform/'diskio.c',platform/'native/return.s',platform/'native/handover.s',fat/'ff.c',fat/'ffunicode.c',
             ROOT/'common/slot_blit.s',platform/'sdk/everdrive.c',platform/'sdk/disk.c',
             platform/'vendor/rtc_ed.c',platform/'vendor/rtc_util.c']
    objects=[]
    for source in sources:
        iwram=source.parent.name=='sdk'
        obj=part/(source.stem+('.iwram.o' if iwram else '.o'))
        extra=['-I'+str(platform/'sdk'),'-w'] if iwram else []
        if source.suffix=='.s':extra+=['-x','assembler-with-cpp']
        run([gcc,*flags,*extra,'-c',source,'-o',obj],source.stem+'-native.log');objects.append(obj)
    script=(sdk/'devkitARM/arm-none-eabi/lib/gba_cart.ld').read_text().replace('ORIGIN = 0x08000000, LENGTH = 32M','ORIGIN = 0x08400000, LENGTH = 1M')
    script=script.replace('*(.rodata)','*(EXCLUDE_FILE (*.iwram*) .rodata)').replace('*(.rodata.*)','*(EXCLUDE_FILE (*.iwram*) .rodata.*)').replace('*iwram.*(.text* .data*)','*iwram.*(.text* .data* .rodata*)')
    linker=part/'payload.ld';linker.write_text(script)
    specs=part/'payload.specs';specs.write_text('%include <sync-none.specs>\n*link:\n+ --gc-sections --no-warn-rwx-segments\n\n*startfile:\ngba_crt0%O%s crti%O%s crtbegin%O%s\n\n')
    elf=part/'menu.elf';rom=part/'menu.gba'
    run([gcc,*flags,'-specs='+str(specs),'-Wl,-T,'+str(linker),'-Wl,-Map,'+str(part/'menu.map'),'-Wl,--undefined=SlotMini_Handover',*objects,'-L'+str(sdk/'libgba/lib'),'-lgba','-o',elf],'frontend-native-link.log')
    run([binary/'arm-none-eabi-objcopy.exe','-O','binary',elf,rom],'frontend-native-copy.log')
    run([sdk/'tools/bin/gbafix.exe',rom,'-tSLOT ADV MINI','-cSLTM'],'frontend-native-fix.log')
    data=rom.read_bytes();rom.write_bytes(data+b'\xff'*(-len(data)%512))
    if rom.stat().st_size>0x100000:raise RuntimeError('Mini frontend exceeds native read limit')
    sections=run([binary/'arm-none-eabi-size.exe','-A',elf],'frontend-native-sections.txt')
    for name,size,address in re.findall(r'^(\.\S+)\s+(\d+)\s+(\d+)',sections,re.M):
        size,address=int(size),int(address)
        if 0x02000000<=address<0x02040000 and address+size>0x0203f000:raise RuntimeError('Mini EWRAM budget exceeded')
        if 0x03000000<=address<0x03008000 and address+size>0x03007000:raise RuntimeError('Mini IWRAM budget exceeded')
    symbols=run([binary/'arm-none-eabi-nm.exe','-n',elf],'frontend-native-symbols.txt')
    addresses={line.split()[-1]:int(line.split()[0],16) for line in symbols.splitlines() if len(line.split())==3}
    run([binary/'arm-none-eabi-objdump.exe','-d',elf],'frontend-native-disassembly.txt')
    native=work/'bridge';native.mkdir(exist_ok=True);objects=[]
    for source in [platform/'native/stub.c']:
        obj=native/(source.stem+'.o');extra=['-x','assembler-with-cpp'] if source.suffix=='.s' else ['-fno-builtin','-fno-tree-loop-distribute-patterns','-ffreestanding']
        run([gcc,*flags,*extra,'-DSLOT_MINI_HANDOVER_ENTRY='+hex(addresses['SlotMini_Handover']),'-DSLOT_MINI_FRONTEND_BYTES='+str(rom.stat().st_size),'-c',source,'-o',obj],source.stem+'-bridge.log');objects.append(obj)
    bridge=native/'stub.elf';stub=native/'stub.bin'
    run([gcc,'-mcpu=arm7tdmi','-mthumb','-mthumb-interwork','-nostdlib','-Wl,--no-warn-rwx-segments','-Wl,-T,'+str(platform/'native/stub.ld'),*objects,'-lgcc','-o',bridge],'bridge-link.log')
    run([binary/'arm-none-eabi-objcopy.exe','-O','binary',bridge,stub],'bridge-copy.log')
    run([binary/'arm-none-eabi-nm.exe','-n',bridge],'bridge-symbols.txt')
    menu=patch(stock.read_bytes(),stub.read_bytes())
    card=output/'SD_CARD';(card/'GBASYS').mkdir(parents=True,exist_ok=True);(card/'SLOTADV').mkdir(exist_ok=True)
    (card/'GBASYS/GBAOS.gba').write_bytes(menu);shutil.copy2(rom,card/'SLOTADV/MINI.BIN')
    restore=output/'RESTORE/GBASYS';restore.mkdir(parents=True,exist_ok=True)
    shutil.copy2(stock,restore/'GBAOS.gba')
    reports=[{'stage':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()} for name,data in [('boot',menu),('frontend',rom.read_bytes())]]
    report={'target':'EverDrive GBA Mini','backend':'native-menu-1.16','hardware_tested':False,'bridge_bytes':stub.stat().st_size,'bridge_budget':LIMIT-STUB,'stages':reports,'stock_sha256':hashlib.sha256(stock.read_bytes()).hexdigest()}
    (work/'build.json').write_text(json.dumps(report,indent=2)+'\n');return report

def package(output,emulator,converter,studio):
    card=output/'SD_CARD';card.mkdir(parents=True,exist_ok=True)
    (card/'USERNAME.TXT').write_bytes(b'')
    for name in ('GBA','GB','GBC'):(card/'Games'/name).mkdir(parents=True,exist_ok=True)
    (card/'SYSTEM/SLOT/MINI').mkdir(parents=True,exist_ok=True)
    if emulator:
        emu=card/'GBASYS/emu';emu.mkdir(parents=True,exist_ok=True)
        for name in ('gb.gba','gbc.gba'):shutil.copy2(emulator,emu/name)
    if converter:shutil.copy2(converter,output/'Label Converter.exe')
    if studio:
        (output/'THEME_STUDIO').mkdir(exist_ok=True);shutil.copy2(studio,output/'THEME_STUDIO/Theme Studio.exe')
    from release_guides import guide
    version=re.search(r'SLOT_DISPLAY_VERSION "([^"]+)"',(ROOT/'common/slot_version.h').read_text()).group(1)
    (output/'README.txt').write_text(guide('everdrive-mini',version),encoding='utf-8',newline='\n')
    archive=output.parent/(output.name+'.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        for path in sorted(output.rglob('*')):z.write(path,path.relative_to(output))
    return archive

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--devkitpro',type=Path,default=Path('C:/devkitPro'))
    p.add_argument('--stock-menu',type=Path,required=True)
    p.add_argument('--output',type=Path,default=ROOT/'dist/slot-advance-everdrive-mini-native-test')
    p.add_argument('--emulator',type=Path);p.add_argument('--converter',type=Path);p.add_argument('--studio',type=Path)
    a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
    report=build(a.devkitpro.resolve(),ROOT/'work/everdrive-mini',out,a.stock_menu.resolve())
    report['archive']=str(package(out,a.emulator,a.converter,a.studio))
    (ROOT/'work/everdrive-mini/build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
