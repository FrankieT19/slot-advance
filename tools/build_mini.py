"""Build the local EverDrive GBA Mini boot menu. Never touches an SD card."""
from pathlib import Path
import argparse, hashlib, json, re, shutil, subprocess, zipfile
ROOT=Path(__file__).resolve().parents[1]

def build(sdk,work,output):
    platform=ROOT/'platform/everdrive-mini';binary=sdk/'devkitARM/bin'
    gcc=binary/'arm-none-eabi-gcc.exe'
    work.mkdir(parents=True,exist_ok=True)
    def run(args,log):
        p=subprocess.run([str(x) for x in args],capture_output=True,text=True)
        (work/log).write_text(p.stdout+p.stderr)
        if p.returncode:raise RuntimeError(log+': '+p.stdout+p.stderr)
        return p.stdout
    reports=[]
    for boot in (True,False):
        part=work/('boot' if boot else 'frontend');part.mkdir(exist_ok=True)
        fat=part/'fatfs';shutil.copytree(ROOT/'kernels/omega/source/ff15',fat,dirs_exist_ok=True)
        config=(fat/'ffconf.h').read_text()
        values={'FF_USE_FASTSEEK':int(not boot),'FF_PRINT_LLI':0,'FF_PRINT_FLOAT':0,
                'FF_FS_NORTC':1,'FF_USE_LFN':0 if boot else 1,'FF_FS_EXFAT':0 if boot else 1,
                'FF_FS_READONLY':int(boot),'FF_USE_STRFUNC':0 if boot else 1,
                'FF_FS_RPATH':0 if boot else 2}
        for name,value in values.items():config=re.sub(r'(#define\s+'+name+r'\s+)\d+',lambda m:m[1]+str(value),config)
        (fat/'ffconf.h').write_text(config)
        flags=['-Os','-g','-mcpu=arm7tdmi','-mthumb','-mthumb-interwork','-ffunction-sections','-fdata-sections',
               '-Wall','-Wextra','-Wno-pointer-sign','-Wno-unused-function','-Wno-unused-variable','-Wno-sign-compare',
               '-I'+str(part),'-I'+str(platform),'-I'+str(platform/'vendor'),'-I'+str(ROOT/'common'),
               '-I'+str(sdk/'libgba/include')]
        sources=[platform/('boot.c' if boot else 'main.c'),platform/'diskio.c',fat/'ff.c',
                 platform/'vendor/cart/cart_io.c',platform/'vendor/cart/cart_sd.c']
        if not boot:sources += [fat/'ffunicode.c',ROOT/'common/slot_blit.s',platform/'loader.c',platform/'reset.s',
            *[platform/'vendor'/n for n in ('savesd.c','savexfer.c','savetype.c','krikzz_reg.c','rtc_ed.c','rtc_util.c')]]
        objects=[]
        for source in sources:
            iwram=source.name == 'cart_io.c'
            target=part/(source.stem+('.iwram.o' if iwram else '.o'))
            run([gcc,*flags,'-c',source,'-o',target],part.name+'-'+source.stem+'.log');objects.append(target)
        script=(sdk/'devkitARM/arm-none-eabi/lib/gba_cart.ld').read_text()
        if not boot:
            script=script.replace('ORIGIN = 0x08000000, LENGTH = 32M','ORIGIN = 0x08400000, LENGTH = 2M')
            script+='\nPROVIDE(savesd_buf = pReadCache);\n'
        # Critical driver constants must move with the driver, not stay in ROM.
        script=script.replace('*(.rodata)','*(EXCLUDE_FILE (*.iwram*) .rodata)').replace('*(.rodata.*)','*(EXCLUDE_FILE (*.iwram*) .rodata.*)')
        script=script.replace('*iwram.*(.text* .data*)','*iwram.*(.text* .data* .rodata*)')
        linker=part/'menu.ld';linker.write_text(script)
        specs=part/'menu.specs';specs.write_text('%include <sync-none.specs>\n*link:\n+ --gc-sections --no-warn-rwx-segments\n\n*startfile:\ngba_crt0%O%s crti%O%s crtbegin%O%s\n\n')
        elf=part/'menu.elf';rom=part/'menu.gba'
        run([gcc,*flags,'-specs='+str(specs),'-Wl,-T,'+str(linker),'-Wl,-Map,'+str(part/'menu.map'),*objects,
             '-L'+str(sdk/'libgba/lib'),'-lgba','-o',elf],part.name+'-link.log')
        run([binary/'arm-none-eabi-objcopy.exe','-O','binary',elf,rom],part.name+'-copy.log')
        run([sdk/'tools/bin/gbafix.exe',rom,'-tSLOT ADVANCE','-cSLTM'],part.name+'-fix.log')
        if rom.stat().st_size>(0x20000 if boot else 0x200000):raise RuntimeError('Mini '+part.name+' exceeds ROM allocation')
        sections=run([binary/'arm-none-eabi-size.exe','-A',elf],part.name+'-sections.txt')
        for name,size,address in re.findall(r'^(\.\S+)\s+(\d+)\s+(\d+)',sections,re.M):
            size,address=int(size),int(address)
            if 0x02000000<=address<0x02040000 and address+size>0x0203f000:raise RuntimeError('Mini EWRAM budget exceeded')
            if 0x03000000<=address<0x03008000 and address+size>0x03007000:raise RuntimeError('Mini IWRAM budget exceeded')
        symbols=run([binary/'arm-none-eabi-nm.exe','-n',elf],part.name+'-symbols.txt')
        addresses={line.split()[-1]:int(line.split()[0],16) for line in symbols.splitlines() if len(line.split())==3}
        if not boot:
            if addresses['savesd_buf']!=addresses['pReadCache']:raise RuntimeError('Save scratch no longer aliases the framebuffer')
            # A future compiler/library change must not silently put a call
            # back into ROM after destructive streaming has started.
            for obj in (part/'loader.o',part/'cart_io.iwram.o'):
                relocations=run([binary/'arm-none-eabi-objdump.exe','-r',obj],obj.stem+'-relocations.txt')
                section=''
                for line in relocations.splitlines():
                    match=re.match(r'RELOCATION RECORDS FOR \[(.*)\]:',line)
                    if match:section=match[1];continue
                    if obj.name=='loader.o' and section!='.iwram':continue
                    if obj.name!='loader.o' and not section.startswith(('.text','.iwram','.rodata')):continue
                    fields=line.split()
                    if len(fields)!=3 or not fields[1].startswith('R_ARM_'):continue
                    target=fields[2].split('+')[0]
                    if target.startswith(('.bss','.data','.sbss','.rodata','.iwram')):continue
                    target=target.removeprefix('.text.')
                    address=addresses.get(target)
                    if address is None or not (0x02000000<=address<0x02040000 or 0x03000000<=address<0x03007000):
                        raise RuntimeError('Mini destructive loader has a non-RAM dependency: '+target)
        run([binary/'arm-none-eabi-objdump.exe','-d',elf],part.name+'-disassembly.txt')
        reports.append({'stage':part.name,'bytes':rom.stat().st_size,'sha256':hashlib.sha256(rom.read_bytes()).hexdigest()})
        target=output/('SD_CARD/GBASYS/GBAOS.gba' if boot else 'SD_CARD/SLOTADV/MINI.BIN')
        target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(rom,target)
    return reports

def package(output,emulator,converter,studio):
    card=output/'SD_CARD';card.mkdir(parents=True,exist_ok=True)
    (card/'USERNAME.TXT').write_bytes(b'')
    for name in ('GBA','GB','GBC'):(card/'Games'/name).mkdir(parents=True,exist_ok=True)
    (card/'SYSTEM/SLOT/MINI').mkdir(parents=True,exist_ok=True)
    if emulator:
        emu=card/'GBASYS/emu';emu.mkdir(parents=True,exist_ok=True)
        shutil.copy2(emulator,emu/'SLOTGB.GBA')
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
    p.add_argument('--output',type=Path,default=ROOT/'dist/slot-advance-everdrive-mini-local')
    p.add_argument('--emulator',type=Path);p.add_argument('--converter',type=Path);p.add_argument('--studio',type=Path)
    a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
    report=build(a.devkitpro.resolve(),ROOT/'work/everdrive-mini',out)
    archive=package(out,a.emulator,a.converter,a.studio)
    report={'target':'EverDrive GBA Mini','hardware_tested':False,'stages':report,'archive':str(archive)}
    (ROOT/'work/everdrive-mini/build.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
