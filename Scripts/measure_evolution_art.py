"""Measure unchanged generated Evolution atlases; no image pixels are written."""
from pathlib import Path
import hashlib, json
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'ArtSource/Evolutions'
# Actual row boundaries measured against authored silhouettes (not equal-cell slicing).
SHEETS = [
    ('DivineSpark-Source.png','DivineSpark',['DivineSpark'],[0,724],32),
    ('TravelForms-Revision02.png','TravelForms', ['SpiritBird','Boulder','TyphonDragon','Phoenix','SeaHorse','WaterSerpent'],[0,220,386,535,712,908,1086],48),
    ('SummonForms-Revision02.png','SummonForms',['SpectralGuardian','SpectralReaper','BoneBallista','SpectralSkiff','HadesWolf','GraveColossus'],[0,297,551,769,995,1210,1536],48),
    ('GrowthForms-Source.png','GrowthForms',['HydraVine','BloomWalker','IcePillar','LamentShade'],[0,253,493,777,1024],48),
    ('Monolith-Source.png','Monolith',['Monolith'],None,48),
]
# Connected solid-silhouette bounds inspected on each unchanged source. Several
# weapons and roots cross nominal cell borders, so equal columns are not crops.
BOUNDS = {
 'SpiritBird':[[67,24,305,207],[402,82,698,188],[780,86,1034,218],[1143,32,1398,207]],
 'Boulder':[[89,231,293,373],[446,231,649,369],[791,231,989,373],[1139,227,1348,373]],
 'TyphonDragon':[[32,398,345,517],[390,398,716,517],[756,401,1063,521],[1101,400,1420,517]],
 'Phoenix':[[73,529,315,708],[429,531,712,701],[762,552,1068,701],[1129,527,1383,703]],
 'SeaHorse':[[62,710,332,894],[413,710,692,899],[780,717,1045,894],[1129,715,1395,899]],
 'WaterSerpent':[[53,908,345,1057],[391,908,716,1056],[772,908,1076,1057],[1121,904,1408,1069]],
 'SpectralGuardian':[[28,42,190,278],[239,91,498,276],[506,91,798,276],[768,89,994,276]],
 'SpectralReaper':[[28,307,214,538],[258,307,478,529],[502,355,752,530],[766,363,1015,529]],
 'BoneBallista':[[28,566,226,757],[262,561,473,751],[521,567,794,750],[797,569,993,753]],
 'SpectralSkiff':[[21,784,244,986],[275,783,505,985],[527,784,760,987],[783,783,1006,986]],
 'HadesWolf':[[26,1009,247,1201],[262,1029,493,1198],[510,1034,742,1208],[751,1001,1011,1184]],
 'GraveColossus':[[27,1227,235,1514],[262,1225,506,1508],[497,1267,749,1504],[777,1201,1011,1508]],
 'HydraVine':[[12,61,376,244],[383,78,753,244],[753,21,1114,244],[1120,31,1527,249]],
 'BloomWalker':[[15,269,349,491],[404,259,752,494],[807,257,1121,493],[1184,278,1513,488]],
 'IcePillar':[[60,641,321,769],[419,571,716,769],[789,486,1109,772],[1147,506,1501,778]],
 'LamentShade':[[31,780,265,1011],[401,780,689,1011],[750,783,1074,1012],[1092,793,1522,1011]],
}
# Clear empty corners of intersecting source bounding boxes; these rectangles
# contain only a neighboring pose, never the selected silhouette.
CUTOUTS={
 ('SpectralGuardian',2):[[766,198,799,277]],
 ('SpectralGuardian',3):[[768,160,800,198]],
 ('BloomWalker',2):[[942,485,981,495]],
 ('IcePillar',2):[[789,486,938,500],[993,486,1111,500]],
}
# Actual-game review: long attack padding must not spend the standing body's
# detail budget. Keep these two bodies about 32 samples tall; the extra canvas
# contains transparent travel/weapon space (and the shade's extended breath).
BODY_SAMPLE_HEIGHT={'LamentShade':231,'HadesWolf':192}

def main():
    out={'alpha_cutoff':.55,'source_pixels_unchanged':True,'forms':[],'sources':[]}
    for filename, texture, names, ys, budget in SHEETS:
        path=SOURCE/filename
        im=Image.open(path).convert('RGBA');a=np.asarray(im)[:,:,3]
        w,h=im.size
        ys=ys or [0,h]
        assert len(ys)==len(names)+1 and ys[-1]==h,(filename,im.size,ys)
        out['sources'].append({'filename':filename,'texture':texture,'width':w,'height':h,'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
        for row,name in enumerate(names):
            frames=[]
            for column in range(4):
                x0,x1=round(w*column/4),round(w*(column+1)/4)
                y0,y1=ys[row],ys[row+1]
                # Crops are constrained to their measured source row and column;
                # content bounds prevent neighboring poses leaking into the shared canvas.
                yy,xx=np.where(a[y0:y1,x0:x1]>140)
                assert len(xx)>20,(name,column)
                bounds=BOUNDS.get(name,[])[column] if name in BOUNDS else [int(xx.min()+x0),int(yy.min()+y0),int(xx.max()+x0+1),int(yy.max()+y0+1)]
                # Stable actual ground anchors, not the nominal grid center.
                b0,b1,b2,b3=bounds
                foot=np.where(a[max(b1,b3-10):b3,b0:b2]>180)[1]
                px=round(float(np.mean(foot))+b0) if len(foot) else (b0+b2)//2
                if name in ['SpiritBird','TyphonDragon','Phoenix','SeaHorse','WaterSerpent','HydraVine']:
                    px=(b0+b2)//2
                cuts=CUTOUTS.get((name,column),[]);cuts=cuts+[[0,0,0,0]]*(2-len(cuts))
                frames.append({'bounds':bounds,'pivot':[px,int(bounds[3])], 'cell':[x0,y0,x1,y1], 'exclude':cuts})
            cw=max(max(f['pivot'][0]-f['bounds'][0],f['bounds'][2]-f['pivot'][0])*2 for f in frames)+12
            ch=max(f['bounds'][3]-f['bounds'][1] for f in frames)+12
            # All poses retain a shared pixel scale, bottom ground/foot pivot and canvas.
            for f in frames:
                px,py=f['pivot'];f['canvas']=[px-cw/2,py-ch+6,cw,ch];f['anchor']=[.5,(ch-6)/ch]
            aspect=cw/ch
            canvas_grid=[max(12,round(budget*min(1,aspect))),max(12,round(budget/max(1,aspect)))]
            if name in BODY_SAMPLE_HEIGHT:
                units_per_sample=BODY_SAMPLE_HEIGHT[name]/32
                canvas_grid=[round(cw/units_per_sample),round(ch/units_per_sample)]
            out['forms'].append({'name':name,'texture':texture,'source_size':[w,h],'grid':budget,'canvas_grid':canvas_grid,'frames':frames,'fps':8 if name=='DivineSpark' else 10})
    (SOURCE/'ArtMeasurements.json').write_text(json.dumps(out,indent=2)+'\n')
    header=['#pragma once','// Measured source regions. Generated by Scripts/measure_evolution_art.py.','namespace RogueAscensionArt {',
        'enum class EForm : uint8 { '+', '.join(f['name'] for f in out['forms'])+', Count };',
        'struct FFrame { float X,Y,W,H,MinX,MinY,MaxX,MaxY,AnchorX,AnchorY;float Cuts[8]; };',
        'struct FDefinition { const TCHAR* Name;const TCHAR* TextureName;float SourceW,SourceH;float Grid,FPS,GridX,GridY;FFrame Frames[4]; };',
        'inline const FDefinition& Definition(EForm Form) { static const FDefinition Data[] = {']
    for f in out['forms']:
        header.append('{TEXT("%s"),TEXT("%s"),%s,%s,%s,%s,%s,%s,{'%(f['name'],f['texture'],*f['source_size'],f['grid'],f['fps'],*f['canvas_grid']))
        for frame in f['frames']:
            values=frame['canvas']+frame['bounds']+frame['anchor']
            cuts=[n for cut in frame['exclude'] for n in cut]
            header.append('{'+','.join(f'{v:.6f}f' for v in values)+',{'+','.join(f'{v:.6f}f' for v in cuts)+'}},')
        header.append('}},')
    header.extend(['};return Data[FMath::Clamp(int32(Form),0,int32(EForm::Count)-1)];}','}'])
    (ROOT/'Source/ProjectRogue/RogueAscensionArtData.h').write_text('\n'.join(header)+'\n')
    print('Measured',len(out['forms']),'forms,',len(out['forms'])*4,'frames; sources unchanged')

if __name__=='__main__':main()
