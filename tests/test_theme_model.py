"""Image fitting, native colour matching, corruption and safe SD writes."""
from pathlib import Path
import json,sys,tempfile,unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from theme_model import *

class ThemeTests(unittest.TestCase):
    def test_centre_crop_horizontal_and_vertical(self):
        for size,boxes in [((480,160),[(0,0,120,160),(360,0,480,160)]),((240,480),[(0,0,240,160),(0,320,240,480)])]:
            image=Image.new('RGB',size,'blue')
            for box in boxes:image.paste('red',box)
            cropped=fit_background(image,True);stretched=fit_background(image,False)
            self.assertEqual(cropped.getpixel((120,80)),(0,0,255))
            self.assertEqual(cropped.getpixel((20,20)),(0,0,255))
            self.assertNotEqual(stretched.getpixel((20,20)),(0,0,255))
        image=Image.new('RGB',SIZE,(17,99,204));self.assertEqual(fit_background(image).tobytes(),image.tobytes())
    def test_native_header_and_corruption(self):
        data=build_theme(Image.new('RGB',SIZE,'navy'),'#426980')
        self.assertEqual(len(data),113320);validate_theme(data)
        for position in [0,8,10,12,16,17,32,36,40,len(data)-1]:
            damaged=bytearray(data);damaged[position]^=0x80
            with self.assertRaises(ValueError):validate_theme(bytes(damaged))
        for length in [0,39,40,113319]:
            with self.assertRaises(ValueError):validate_theme(data[:length])
    def test_plastic_mean_matches_in_both_styles(self):
        for tint in ['#242429','#e0e0dc','#426980','#c43c69','#267830','#000000','#ffffff']:
            layers=tinted_layers(parse_colour(tint));means=[]
            for front in (layers[1],layers[3]):
                image=decode_pixels(front,(240,19));points=housing_positions(image)
                means.append([sum(image.getpixel(p)[c] for p in points)/len(points) for c in range(3)])
            for a,b in zip(*means):self.assertLessEqual(abs(a-b),3,(tint,means))
            target=rgb555(colour555(parse_colour(tint)))
            for mean in means:
                for a,b in zip(mean,target):self.assertLessEqual(abs(a-b),4,(tint,means,target))
    def test_save_preserves_user_files_and_failed_save_preserves_theme(self):
        with tempfile.TemporaryDirectory() as folder:
            card=Path(folder);(card/'Games').mkdir();(card/'USERNAME.TXT').write_text('Frankie')
            (card/'Games/test.gba').write_bytes(b'USER GAME');(card/'test.sav').write_bytes(b'USER SAVE')
            data=build_theme(Image.new('RGB',SIZE,'navy'));destination=write_theme(card,data)
            self.assertEqual(destination.read_bytes(),data)
            self.assertEqual((card/'USERNAME.TXT').read_text(),'Frankie');self.assertEqual((card/'Games/test.gba').read_bytes(),b'USER GAME');self.assertEqual((card/'test.sav').read_bytes(),b'USER SAVE')
            with patch('theme_model.os.replace',side_effect=OSError('card removed')):
                with self.assertRaises(OSError):write_theme(card,data)
            self.assertEqual(destination.read_bytes(),data);self.assertEqual(list(destination.parent.glob('*.tmp')),[])
            with self.assertRaises(ValueError):write_theme(card,b'invalid')
            self.assertEqual(destination.read_bytes(),data)
        with tempfile.TemporaryDirectory() as empty:
            with self.assertRaises(ValueError):write_theme(empty,data)
    def test_preview_uses_both_fonts_and_styles(self):
        preview=Preview();data=build_theme(Image.new('RGB',SIZE,'navy'))
        for platform in ('omega','pro'):
            a=preview.render(data,True,platform,False,False).tobytes()
            b=preview.render(data,False,platform,False,False).tobytes()
            c=preview.render(data,True,platform,True,False).tobytes()
            d=preview.render(data,True,platform,False,True).tobytes()
            self.assertNotEqual(a,b);self.assertNotEqual(a,c);self.assertNotEqual(a,d)

if __name__=='__main__':unittest.main()
