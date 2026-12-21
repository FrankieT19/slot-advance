"""Custom themes: quantise once, preview with firmware C, write one SD file."""
from pathlib import Path
from functools import lru_cache
import array, ctypes as C, json, os, struct, sys, tempfile, zlib
from PIL import Image, ImageOps, ImageStat

ROOT=Path(getattr(sys,'_MEIPASS',Path(__file__).resolve().parents[1]))
RESOURCES=ROOT/'theme-resources' if getattr(sys,'frozen',False) else ROOT/'work/theme-tool/resources'
SIZE=(240,160)
HEADER=struct.Struct('<8sHHI8HII')
PAYLOAD_BYTES=(240*160+4*240*19)*2
THEME_PATH=Path('SYSTEM/SLOT/THEME.BIN')
MODELS={'EZ-FLASH Omega':'omega','EZ-FLASH Omega DE':'omega-de','EverDrive GBA Pro':'pro'}
BLACK='#242429'
WHITE='#e0e0dc'

def colour555(rgb):
    r,g,b=rgb;return (r>>3)|((g>>3)<<5)|((b>>3)<<10)

def rgb555(value):
    return tuple(((value>>shift)&31)*255//31 for shift in (0,5,10))

def encode_pixels(image,transparent=False):
    image=image.convert('RGBA')
    pixels=image.get_flattened_data() if hasattr(image,'get_flattened_data') else image.getdata()
    values=array.array('H',(0x8000 if transparent and a<128 else colour555((r,g,b))
        for r,g,b,a in pixels))
    if sys.byteorder!='little':values.byteswap()
    return values.tobytes()

def decode_pixels(data,size):
    values=array.array('H');values.frombytes(data)
    if sys.byteorder!='little':values.byteswap()
    result=Image.new('RGBA',size)
    result.putdata([(*rgb555(v),0 if v==0x8000 else 255) for v in values])
    return result

def load_image(path):
    with Image.open(path) as source:
        source.seek(0)
        image=ImageOps.exif_transpose(source).convert('RGBA')
        image.load()
    background=Image.new('RGBA',image.size,'black');background.alpha_composite(image)
    return background.convert('RGB')

def fit_background(image,preserve=True):
    if preserve:return ImageOps.fit(image.convert('RGB'),SIZE,Image.Resampling.LANCZOS,centering=(.5,.5))
    return image.convert('RGB').resize(SIZE,Image.Resampling.LANCZOS)

def parse_colour(value):
    value=value.lstrip('#')
    if len(value)!=6:raise ValueError('Enter a six-digit colour, such as #426980.')
    try:return tuple(int(value[i:i+2],16) for i in (0,2,4))
    except ValueError:raise ValueError('Enter a six-digit colour, such as #426980.') from None

def luminance(rgb):return sum(c*w for c,w in zip(rgb,(.2126,.7152,.0722)))

def contrast(rgb):return (24,24,28) if luminance(rgb)>145 else (248,248,240)

def housing_positions(image):
    return [(x,y) for y in range(8,18) for x in list(range(5,65))+list(range(175,235))
            if image.getpixel((x,y))[3]>=128]

@lru_cache(maxsize=16)
def tinted_layers(tint):
    stock=json.loads((RESOURCES/'stock.json').read_text())
    tone='light' if luminance(tint)>145 else 'dark'
    result=[]
    for style in ('real','flat'):
        source=[]
        for layer in ('back','front'):
            values=stock[f'{style}_{layer}_{tone}']
            image=Image.new('RGBA',(240,19));image.putdata([(*rgb555(v),0 if v==0x8000 else 255) for v in values]);source.append(image)
        sample=housing_positions(source[1])
        reference=sum(luminance(source[1].getpixel(p)[:3]) for p in sample)/len(sample)
        converted=[]
        for layer,image in enumerate(source):
            output=Image.new('RGBA',image.size);pixels=[]
            for y in range(19):
                for x in range(240):
                    r,g,b,a=image.getpixel((x,y))
                    if a<128:pixels.append((0,0,0,0));continue
                    # Retain the screw's metal, shape, transparency and shading.
                    if style=='real' and layer==0 and 115<=x<=125 and y<=10:
                        pixels.append((r,g,b,a));continue
                    light=luminance((r,g,b))
                    # Leave enough headroom for the 5-bit colour steps to
                    # share a calibrated mean without flattening recesses.
                    if light>reference*.3:light=reference+(light-reference)*.35
                    if light<=reference:rgb=[round(c*light/reference) for c in tint]
                    else:rgb=[round(c+(255-c)*(light-reference)/max(1,255-reference)) for c in tint]
                    pixels.append((*[max(0,min(255,c)) for c in rgb],a))
            output.putdata(pixels);converted.append(output)
        # Match the mean plastic colour across the two styles after GBA
        # quantisation, rather than giving the textured style a darker tint.
        from collections import Counter
        target=rgb555(colour555(tint));delta=[]
        for channel in range(3):
            histogram=Counter(converted[1].getpixel(p)[channel] for p in sample)
            def error(shift):
                mean=sum((((max(0,min(255,value+shift))>>3)*255)//31)*count for value,count in histogram.items())/len(sample)
                return (abs(target[channel]-mean),abs(shift))
            delta.append(min(range(-32,33),key=error))
        for layer in range(2):
            image=converted[layer];pixels=[]
            for y in range(19):
                for x in range(240):
                    r,g,b,a=image.getpixel((x,y))
                    if a and luminance(source[layer].getpixel((x,y))[:3])>reference*.3 and not(style=='real' and layer==0 and 115<=x<=125 and y<=10):
                        r,g,b=(max(0,min(255,c+d)) for c,d in zip((r,g,b),delta))
                    pixels.append((r,g,b,a))
            image.putdata(pixels)
        result.extend(encode_pixels(im,True) for im in converted)
    return result

def build_theme(image,tint=BLACK,preserve=True):
    tint=parse_colour(tint) if isinstance(tint,str) else tint
    background=fit_background(image,preserve)
    average=tuple(round(x) for x in ImageStat.Stat(background).mean)
    dark=luminance(average)<120
    panel=tuple(round(c*.22+(24 if dark else 238)*.78) for c in tint)
    selection=tuple(round(c*.75+(215 if dark else 36)*.25) for c in tint)
    shadow=tuple(round(c*.75) for c in average)
    palette=[contrast(tint),contrast(average),panel,contrast(panel),selection,contrast(selection),shadow,tint]
    payload=encode_pixels(background)+b''.join(tinted_layers(tint))
    assert len(payload)==PAYLOAD_BYTES
    header=HEADER.pack(b'SLTTHM1\0',240,160,PAYLOAD_BYTES,*map(colour555,palette),0,0)
    checksum=zlib.crc32(payload,zlib.crc32(header[:32]))
    return header[:32]+struct.pack('<I',checksum)+header[36:]+payload

def validate_theme(data):
    if len(data)!=HEADER.size+PAYLOAD_BYTES:raise ValueError('This theme file is incomplete or uses an unsupported format.')
    h=HEADER.unpack_from(data)
    if h[:4]!=(b'SLTTHM1\0',240,160,PAYLOAD_BYTES) or h[-1] or any(c&0x8000 for c in h[4:12]):
        raise ValueError('This is not a supported slot. advance theme.')
    if zlib.crc32(data[HEADER.size:],zlib.crc32(data[:32]))!=h[-2]:raise ValueError('The theme file is damaged. Save it again from the original image.')
    return h

def write_theme(card,data):
    validate_theme(data);card=Path(card).resolve()
    if not card.is_dir() or not any((card/n).exists() for n in ('Games','edgba','ezkernel.bin','ezkernelnew.bin','SLOTADV','SYSTEM')):
        raise ValueError('Select the top level of your slot. advance SD card, containing Games, SYSTEM or edgba.')
    destination=card/THEME_PATH;destination.parent.mkdir(parents=True,exist_ok=True)
    fd,name=tempfile.mkstemp(prefix='theme-',suffix='.tmp',dir=destination.parent)
    try:
        with os.fdopen(fd,'wb') as f:f.write(data);f.flush();os.fsync(f.fileno())
        if Path(name).read_bytes()!=data:raise OSError('The card could not verify the theme. Check the connection and free space.')
        os.replace(name,destination)
    finally:
        if Path(name).exists():Path(name).unlink()
    return destination

def detect_model(card):
    card=Path(card)
    if (card/'edgba').is_dir():return 'EverDrive GBA Pro'
    if (card/'ezkernelnew.bin').exists():return 'EZ-FLASH Omega DE'
    if (card/'ezkernel.bin').exists():return 'EZ-FLASH Omega'
    return None

def save_to_card(card,data,model,firmware=False):
    if model not in MODELS:raise ValueError('Choose your cartridge first.')
    # Check the bundled update before touching the card.
    sources=[]
    if firmware:
        folder=RESOURCES/'firmware'/MODELS[model]
        names=['ezkernel.bin'] if model=='EZ-FLASH Omega' else ['ezkernelnew.bin'] if model=='EZ-FLASH Omega DE' else ['SLOTADV/FRONTEND.BIN','slot-advance-pro.efu']
        metadata=json.loads((RESOURCES/'firmware.json').read_text())
        import hashlib
        for name in names:
            source=folder/name
            if hashlib.sha256(source.read_bytes()).hexdigest()!=metadata[MODELS[model]][name]:raise ValueError('The bundled update is damaged. Download Theme Studio again.')
            sources.append((source,Path(card)/name))
    destination=write_theme(card,data)
    staged=[]
    try:
        for source,target in sources:
            target.parent.mkdir(parents=True,exist_ok=True)
            fd,name=tempfile.mkstemp(prefix='slot-update-',suffix='.tmp',dir=target.parent)
            staged.append((Path(name),target))
            with os.fdopen(fd,'wb') as f:f.write(source.read_bytes());f.flush();os.fsync(f.fileno())
            if Path(name).read_bytes()!=source.read_bytes():raise OSError('The firmware copy could not be verified. Check the card and try again.')
        for source,target in staged:os.replace(source,target)
    finally:
        for source,_ in staged:
            if source.exists():source.unlink()
    return destination

class Preview:
    def __init__(self):
        self.libs={};self.carts={}
        for platform in ('omega','pro'):
            lib=C.CDLL(str(RESOURCES/f'preview-{platform}.dll'))
            lib.slot_theme_preview.argtypes=[C.c_void_p,C.c_uint,C.c_void_p,C.c_uint,C.c_uint,C.c_uint,C.c_uint,C.c_void_p]
            lib.slot_theme_preview.restype=C.c_uint;self.libs[platform]=lib
        for style in (0,1):self.carts[style]=C.create_string_buffer((RESOURCES/f'carts-{style}.bin').read_bytes())
        self.output=(C.c_uint16*(240*160))()
    def render(self,data,style=True,platform='omega',chunky=True,titles=False,settings=False):
        theme=C.create_string_buffer(data)
        if not self.libs[platform].slot_theme_preview(theme,len(data),self.carts[int(style)],int(style),int(chunky),int(titles),int(settings),self.output):
            raise ValueError('The preview could not read this theme.')
        return decode_pixels(bytes(self.output),SIZE).convert('RGB')
