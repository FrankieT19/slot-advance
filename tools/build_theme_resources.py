"""Build two small preview DLLs from firmware C, and offline sample carts."""
from pathlib import Path
import argparse,ctypes as C,json,re,sys,shutil
from PIL import Image
from convert_labels import compose,Shell
from theme_model import encode_pixels
ROOT=Path(__file__).resolve().parents[1]

def build(tcc,labels,destination):
    destination.mkdir(parents=True,exist_ok=True)
    assets=(ROOT/'common/slot_assets.h').read_text();stock={}
    names={'background':'slot_background'}
    for style,prefix in [('real',''),('flat','flat_')]:
        for layer in ('back','front'):
            for tone in ('dark','light'):names[f'{style}_{layer}_{tone}']=f'slot_{layer}_{prefix}{tone}'
    for name,cname in names.items():
        data=re.search(r'\b'+cname+r'\[\d+\]\s*=\s*\{(.*?)\};',assets,re.S).group(1)
        stock[name]=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]+)',data)]
    (destination/'stock.json').write_text(json.dumps(stock,separators=(',',':')),encoding='utf-8')
    examples=[('golden-sun','Golden Sun',Shell('auto','35353a','solid')),
              ('emerald','Pokemon Emerald',Shell('auto','399c3c','clear')),
              ('mario','Super Mario Advance',Shell('auto','35353a','solid'))]
    for style in (0,1):
        carts=[]
        for name,title,shell in examples:
            with Image.open(labels/(name+'.png')) as label:
                face,_=compose('GBA',title,label,shell,skeuomorphic=bool(style))
            carts.append(encode_pixels(face,True))
        (destination/f'carts-{style}.bin').write_bytes(b''.join(carts))
    lib=C.CDLL(str(tcc/'libtcc.dll'));lib.tcc_new.restype=C.c_void_p
    for name,args in [('tcc_set_lib_path',[C.c_void_p,C.c_char_p]),('tcc_add_include_path',[C.c_void_p,C.c_char_p]),('tcc_add_library_path',[C.c_void_p,C.c_char_p]),('tcc_define_symbol',[C.c_void_p,C.c_char_p,C.c_char_p]),('tcc_set_output_type',[C.c_void_p,C.c_int]),('tcc_add_file',[C.c_void_p,C.c_char_p]),('tcc_output_file',[C.c_void_p,C.c_char_p]),('tcc_delete',[C.c_void_p])]:getattr(lib,name).argtypes=args
    for platform in ('omega','pro'):
        state=lib.tcc_new()
        try:
            lib.tcc_set_lib_path(state,str(tcc).encode())
            for path in [tcc/'include',tcc/'include/winapi',ROOT/'common',ROOT/'platform/everdrive-pro']:lib.tcc_add_include_path(state,str(path).encode())
            lib.tcc_add_library_path(state,str(tcc/'lib').encode())
            if platform=='pro':lib.tcc_define_symbol(state,b'SLOT_EVERDRIVE_PRO',b'1')
            assert lib.tcc_set_output_type(state,3)==0
            assert lib.tcc_add_file(state,str(ROOT/'tools/theme_renderer.c').encode())==0
            assert lib.tcc_output_file(state,str(destination/f'preview-{platform}.dll').encode())==0
        finally:lib.tcc_delete(state)
    print('Built exact firmware preview libraries and six sample carts.')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--tcc',type=Path,default=ROOT/'../tcc/tcc');p.add_argument('--labels',type=Path,default=ROOT/'work/theme-tool/labels');p.add_argument('--output',type=Path,default=ROOT/'work/theme-tool/resources');a=p.parse_args()
    build(a.tcc.resolve(),a.labels.resolve(),a.output.resolve())
