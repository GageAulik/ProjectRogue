"""Isolate unchanged painted poses into padded cells; preserve original PNGs.

Explicitly authorized sprite cleanup: no repainting or resampling. Every source
pixel above alpha16 is copied exactly once; the subvisible alpha fringe is
discarded. The production masked material uses alpha64, so every rendered source
pixel retains its original RGBA value. Original sheets are never overwritten.
"""
from pathlib import Path
import hashlib
import json
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/ArtPreview'

def components(mask):
    parents, spans = [], []
    previous = []
    def find(index):
        while parents[index] != index:
            parents[index] = parents[parents[index]]
            index = parents[index]
        return index
    for y, row in enumerate(mask):
        edges = np.flatnonzero(np.diff(np.r_[False, row, False]))
        current = []
        for x0, x1 in zip(edges[::2], edges[1::2]):
            index = len(parents)
            parents.append(index)
            spans.append((int(x0), int(x1), y))
            for p0, p1, old in previous:
                if x0 <= p1 and x1 >= p0:
                    a, b = find(index), find(old)
                    if a != b:
                        parents[b] = a
            current.append((int(x0), int(x1), index))
        previous = current
    groups = {}
    for index, span in enumerate(spans):
        groups.setdefault(find(index), []).append(span)
    return list(groups.values())

def summarize(parts):
    x0 = min(p[0] for p in parts)
    x1 = max(p[1] for p in parts)
    y0 = min(p[2] for p in parts)
    y1 = max(p[2] for p in parts) + 1
    return [x0, y0, x1, y1], sum(p[1] - p[0] for p in parts)

PIVOTS = {
    # Ground contacts below the torso, not the fur/weapon bounding-box center.
    # The death contacts remain on the support plane as the body collapses.
    'KeianaStudy': [(150,283),(461,282),(770,287),(1080,287),
                    (149,576),(460,577),(770,578),(1080,579),
                    (150,881),(461,873),(770,874),(1080,876),
                    (150,1167),(461,1166),(770,1160),(1080,1162)],
    'HopliteStudy': [(161,302),(478,302),(791,301),(1092,301),
                     (163,607),(478,610),(791,606),(1092,610),
                     (159,906),(478,908),(791,905),(1092,907),
                     (159,1212),(478,1205),(773,1212),(1092,1217)]
}

if __name__ == '__main__':
    for name in ('KeianaStudy', 'HopliteStudy'):
        path = ART / f'{name}.png'
        image = Image.open(path)
        assert image.mode == 'RGBA'
        rgba = np.asarray(image)
        alpha = rgba[:, :, 3]
        groups = components(alpha > 16)
        width, height = image.size
        cell_w, cell_h = width / 4, height / 4
        summaries = [summarize(g) for g in groups]
        primary = [i for i, (_, area) in enumerate(summaries) if area > 1000]
        assert len(primary) == 16, f'Expected sixteen independent main poses: {name}'
        frames = [[] for _ in range(16)]
        major_boxes = {}
        for i in primary:
            b, area = summaries[i]
            index = min(3, int((b[1]+b[3])*.5/cell_h))*4 + min(3, int((b[0]+b[2])*.5/cell_w))
            assert index not in major_boxes, f'Two main poses assigned to {index}'
            major_boxes[index] = b
            frames[index].extend(groups[i])
        for i, g in enumerate(groups):
            if i in primary:
                continue
            b, area = summaries[i]
            x, y = (b[0]+b[2])*.5, (b[1]+b[3])*.5
            def distance(index):
                q = major_boxes[index]
                dx, dy = max(q[0]-x,0,x-q[2]), max(q[1]-y,0,y-q[3])
                return dx*dx + dy*dy + .001*((x-(q[0]+q[2])*.5)**2+(y-(q[1]+q[3])*.5)**2)
            frames[min(major_boxes, key=distance)].extend(g)
        labels = np.full(alpha.shape, -1, dtype=np.int8)
        for index, spans in enumerate(frames):
            for x0, x1, y in spans:
                labels[y, x0:x1] = index
        tile = 448
        contact = (196,392)
        isolated = np.zeros((tile*4,tile*4,4),dtype=np.uint8)
        translated = []
        for index, spans in enumerate(frames):
            px, py = PIVOTS[name][index]
            dx, dy = (index%4)*tile+contact[0]-px, (index//4)*tile+contact[1]-py
            shifted = []
            for x0,x1,y in spans:
                assert (index%4)*tile <= x0+dx < x1+dx <= (index%4+1)*tile
                assert (index//4)*tile <= y+dy < (index//4+1)*tile
                isolated[y+dy,x0+dx:x1+dx] = rgba[y,x0:x1]
                assert np.array_equal(isolated[y+dy,x0+dx:x1+dx],rgba[y,x0:x1])
                shifted.append((x0+dx,x1+dx,y+dy))
            translated.append(shifted)
        assert np.count_nonzero(isolated[:,:,3]>16) == np.count_nonzero(alpha>16)
        assert np.count_nonzero(isolated[:,:,3]>=64) == np.count_nonzero(alpha>=64)
        source_size = list(image.size)
        source_digest = hashlib.sha256(path.read_bytes()).hexdigest()
        production = path.with_name(f'{name}_Isolated.png')
        Image.fromarray(isolated).save(production)
        width = height = tile*4
        production_alpha = isolated[:,:,3]
        production_labels = np.full(production_alpha.shape,-1,dtype=np.int8)
        for index,spans in enumerate(translated):
            for x0,x1,y in spans:
                production_labels[y,x0:x1] = index
        result = []
        preview = Image.new('RGBA',(width,height),(21,25,27,255))
        preview.alpha_composite(Image.fromarray(isolated))
        draw = ImageDraw.Draw(preview)
        for index, spans in enumerate(translated):
            box, area = summarize(spans)
            rect = [max(0,box[0]-2),max(0,box[1]-2),min(width,box[2]+2),min(height,box[3]+2)]
            # Run endpoints describe every assigned pixel. Sixteen directional
            # supports keep the complete silhouette while excluding neighbours
            # that lie inside an expanded rectangular frame's empty corners.
            points = np.asarray([(x,y+.5) for x0,x1,y in spans for x in (x0+.5,x1-.5)],dtype=float)
            angles = np.linspace(0,2*np.pi,16,endpoint=False)
            normals = np.c_[np.cos(angles),np.sin(angles)]
            supports = (points @ normals.T).max(axis=0) + 1.0
            planes = [[float(n[0]*width),float(n[1]*height),float(s),1.] for n,s in zip(normals,supports)]
            # Scale plane coefficients to consistent whole-sheet UV units.
            planes = [[a/width,b/width,c/width,d] for a,b,c,d in planes]
            yy, xx = np.nonzero((production_alpha[rect[1]:rect[3],rect[0]:rect[2]]>16))
            xx, yy = xx+rect[0], yy+rect[1]
            inside = (((np.c_[xx+.5,yy+.5] @ normals.T)-supports)<=1.e-7).all(axis=1)
            neighbors = int(np.count_nonzero(inside & (production_labels[yy,xx]!=index)))
            assert neighbors == 0, f'{name} frame {index} admits {neighbors} neighbour pixels'
            pivot = [(index%4)*tile+contact[0],(index//4)*tile+contact[1]]
            result.append(dict(index=index,rect=rect,alpha_bounds=box,pivot=pivot,clip_planes=planes,
                               original_pivot=PIVOTS[name][index],original_alpha_bounds=summarize(frames[index])[0],
                               neighbor_pose_pixels_admitted=neighbors,source_alpha_pixels=area))
            draw.rectangle(rect,outline=(145,182,170,255),width=1)
            x,y = pivot
            draw.line((x-9,y,x+9,y),fill=(251,198,95,255),width=2)
            draw.line((x,y-9,x,y+9),fill=(251,198,95,255),width=2)
            draw.text((rect[0]+3,rect[1]+3),str(index),fill=(255,227,143,255))
        report = dict(source=production.name,sha256=hashlib.sha256(production.read_bytes()).hexdigest(),size=[width,height],grid=[4,4],
                      original_source=path.name,original_sha256=source_digest,original_size=source_size,
                      raster_processing='Whole poses copied without repainting or resampling into padded cells; alpha16 fringe removed; original PNG preserved',
                      alpha_measurement_threshold=16,visible_source_pixels_preserved=int(np.count_nonzero(alpha>=64)),
                      anchor_method='Authored ground contacts under torso; stable support plane through death row',frames=result)
        path.with_name(f'{name}Frames.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
        diagnostic = ROOT / 'Saved/Validation/ArtPreview/Measurements'
        diagnostic.mkdir(parents=True,exist_ok=True)
        preview.save(diagnostic / f'{name}-Anchors.png')
        assert hashlib.sha256(path.read_bytes()).hexdigest() == source_digest
        print(name, '16 isolated/measured frames; zero neighbouring pixels admitted; every visible RGBA pixel preserved; original unchanged; SHA256', report['sha256'])
