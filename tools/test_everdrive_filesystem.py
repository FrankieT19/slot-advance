"""Compile/run the real Pro filesystem facade with a single-file MCU mock."""
from pathlib import Path
import argparse,ctypes as C,json,tempfile
ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tcc',type=Path,required=True)
    args=parser.parse_args();base=args.tcc.resolve()
    with tempfile.TemporaryDirectory(dir=ROOT/'work') as directory:
        tcc=C.CDLL(str(base/'libtcc.dll'));tcc.tcc_new.restype=C.c_void_p
        for name,types in [('tcc_set_lib_path',[C.c_void_p,C.c_char_p]),('tcc_add_include_path',[C.c_void_p,C.c_char_p]),('tcc_add_library_path',[C.c_void_p,C.c_char_p]),('tcc_set_output_type',[C.c_void_p,C.c_int]),('tcc_add_file',[C.c_void_p,C.c_char_p]),('tcc_output_file',[C.c_void_p,C.c_char_p]),('tcc_delete',[C.c_void_p])]:getattr(tcc,name).argtypes=types
        state=tcc.tcc_new();dll=Path(directory)/'filesystem.dll'
        try:
            tcc.tcc_set_lib_path(state,str(base).encode())
            for path in [base/'include',base/'include/winapi']:tcc.tcc_add_include_path(state,str(path).encode())
            tcc.tcc_add_library_path(state,str(base/'lib').encode())
            assert tcc.tcc_set_output_type(state,3)==0
            assert tcc.tcc_add_file(state,str(ROOT/'tests/everdrive_filesystem.c').encode())==0
            assert tcc.tcc_output_file(state,str(dll).encode())==0
        finally:tcc.tcc_delete(state)
        library=C.CDLL(str(dll));assert library.run_tests()==0
        handle=library._handle;del library
        C.windll.kernel32.FreeLibrary.argtypes=[C.c_void_p];C.windll.kernel32.FreeLibrary(handle)
    report={'status':'pass','scope':'Interleaved logical streams, line cache and raw reads, non-truncating reopen, EOF, directory flags, copy/delete rename, copy/close failures, relative paths and closed handles. MCU mocked.'}
    (ROOT/'work/everdrive-pro/filesystem-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
