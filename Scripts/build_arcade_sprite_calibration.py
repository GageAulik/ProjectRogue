"""Measure a renderer-only affine camera correction for untouched sprite sources.

No raster is resized, repainted, or rewritten. The generated header records a
transparent logical canvas and inverse UV transform; the renderer quantizes the
OUTPUT grid before evaluating this transform. Manually sampled edges are evidence
with endpoint uncertainty, not certification of every painted edge.
"""
from __future__ import annotations

import hashlib
import json
import math
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "ArtSource/LobbyRestart/ArcadeSanctuary-20261009"
TARGET = math.sin(math.radians(50.0))
TARGET_ANGLE = math.degrees(math.atan(TARGET))


def edge(name, a, b, family, fit=False, contour=None):
    result = {"feature": name, "a": a, "b": b, "family": family, "fit": fit}
    if contour:
        result["alpha_contour"] = contour
    return result


# Endpoints follow visible architectural boundaries. Cloth, flame, vegetation,
# cracks, and sloping canopy seams are deliberately excluded. The two fit edges
# establish the map; the other traces are independent local consistency checks.
SPECS = [
    dict(family="Monument", station=8, source="Monument/Monument-Generated02.png",
         logical_width=200, pivot=[.52, .86], endpoint_uncertainty_px=1,
         edges=[
             edge("bottom tread long alpha boundary", [350,1220],[1159,904], "up", True,
                  dict(x_range=[350,1159],boundary="bottom",threshold=128)),
             edge("rear capital positive alpha boundary", [1064,123],[1139,169], "down", True,
                  dict(x_range=[1064,1139],boundary="top",threshold=128)),
             edge("rear capital negative alpha boundary", [955,158],[1039,121], "up", False,
                  dict(x_range=[955,1039],boundary="top",threshold=128)),
             edge("left column upright", [127,590],[127,921], "vertical"),
         ]),
    dict(family="Library", station=6, source="Library/Library-Generated01.png",
         logical_width=70, pivot=[.50,.90], endpoint_uncertainty_px=5,
         edges=[
             edge("top slab front long rim", [177,342],[569,612], "down", True),
             edge("top slab right short rim", [569,612],[855,466], "up", True),
             edge("middle shelf long front rim", [216,677],[570,922], "down"),
             edge("bottom shelf long front rim", [210,922],[569,1168], "down"),
             edge("right cabinet upright", [641,675],[641,1375], "vertical"),
         ]),
    dict(family="Equipment", station=2, source="Equipment/Equipment-Generated02.png",
         logical_width=200, pivot=[.52,.78], endpoint_uncertainty_px=6,
         edges=[
             edge("long header top front edge", [439,223],[1521,557], "down", True),
             edge("left return header top edge", [88,312],[316,193], "up", True),
             edge("bench front top edge", [307,525],[859,699], "down"),
             edge("rear cap short top edge", [255,166],[322,124], "up"),
             edge("right upright", [1495,582],[1495,755], "vertical"),
         ]),
    dict(family="Merchant", station=4, source="Merchant/Merchant-Generated01.png",
         logical_width=140, pivot=[.515,.78], endpoint_uncertainty_px=5,
         edges=[
             edge("rear left counter top edge", [215,694],[347,766], "down", True),
             edge("rear left counter side edge", [215,694],[292,653], "up", True),
             edge("rear mast cap right", [449,86],[494,113], "down"),
             edge("rear mast cap left", [406,112],[449,86], "up"),
             edge("right mast upright", [1075,635],[1075,885], "vertical"),
         ]),
    dict(family="Chest", station=1, source="Chest/Chest-Generated01.png",
         logical_width=62, pivot=[.5,.84], endpoint_uncertainty_px=5,
         edges=[
             edge("flat front base lower beam", [242,848],[644,1087], "down", True),
             edge("flat side base lower beam", [819,1080],[1033,953], "up", True),
             edge("flat front upper frame", [269,680],[627,889], "down"),
             edge("flat side upper frame", [785,872],[1075,702], "up"),
             edge("front corner upright", [697,965],[697,1100], "vertical"),
         ]),
    dict(family="Portal", station=0, source="Portal/Portal-Generated01.png",
         logical_width=124, pivot=[.5,.87], endpoint_uncertainty_px=5,
         edges=[
             edge("lintel upper long rim", [168,431],[677,47], "up", True),
             edge("lintel short far end", [677,47],[855,198], "down", True),
             edge("lintel lower long rim", [355,578],[854,203], "up"),
             edge("lintel short near end", [169,436],[355,579], "down"),
             edge("right jamb upright", [765,438],[765,1021], "vertical"),
         ]),
    dict(family="Canopy", station=7, source="Canopy/Canopy-Generated03.png",
         logical_width=214, pivot=[.606,.96], endpoint_uncertainty_px=7,
         edges=[
             edge("countertop front long rim", [654,957],[1032,769], "up", True),
             edge("countertop left short rim", [504,849],[654,957], "down", True),
             edge("countertop rear long rim", [504,849],[880,664], "up"),
             edge("countertop right short rim", [880,664],[1032,769], "down"),
             edge("left capital long rim", [84,609],[213,535], "up"),
             edge("left capital short rim", [84,609],[213,694], "down"),
             edge("left stone shaft upright", [132,742],[132,948], "vertical"),
         ],
         ground_landmarks={"left_stone_foot":[.164,.93],
                           "right_stone_foot":[.882,.587],
                           "rear_wood_mast_foot":[.082,.741],
                           "table_front_ground_center":[.60,.848]}),
]


def calibrate(spec):
    source = (OUT / spec["source"]).resolve()
    image = Image.open(source)
    width, height = image.size
    edges = [dict(e) for e in spec["edges"]]
    alpha = image.getchannel("A").load()
    for e in edges:
        if "alpha_contour" not in e:
            continue
        method = e["alpha_contour"]
        x0,x1 = method["x_range"]
        points=[]
        for x in range(x0,x1+1):
            solid = [y for y in range(height) if alpha[x,y] > method["threshold"]]
            assert solid, (spec["family"],e["feature"],x)
            points.append([x,solid[0] if method["boundary"] == "top" else solid[-1]])
        mean_x=sum(p[0] for p in points)/len(points)
        mean_y=sum(p[1] for p in points)/len(points)
        slope_fit=sum((x-mean_x)*(y-mean_y) for x,y in points)/sum((x-mean_x)**2 for x,y in points)
        intercept=mean_y-slope_fit*mean_x
        rms=(sum((y-(slope_fit*x+intercept))**2 for x,y in points)/len(points))**.5
        e["declared_contour_endpoints"]=[e["a"],e["b"]]
        e["a"]=[x0,slope_fit*x0+intercept]
        e["b"]=[x1,slope_fit*x1+intercept]
        e["measurement"]=dict(method="Least-squares regression of actual alpha contour pixels",
                              sample_count=len(points),slope=slope_fit,intercept=intercept,
                              rms_error_source_pixels=rms)
    fit = {e["family"]: e for e in edges if e["fit"]}
    slope = lambda e: (e["b"][1] - e["a"][1]) / (e["b"][0] - e["a"][0])
    up, down = slope(fit["up"]), slope(fit["down"])
    scale_y = 2 * TARGET / (down - up)
    shear_y = TARGET - scale_y * down
    y_min = min(0., shear_y * width)
    unpadded_height = scale_y * height + abs(shear_y) * width
    native_scale = spec["logical_width"] / width
    logical_height = math.ceil(unpadded_height * native_scale)
    padded_height = logical_height / native_scale
    inverse_uv = [-shear_y * width / (scale_y * height),
                  padded_height / (scale_y * height),
                  y_min / (scale_y * height)]
    assert scale_y > 0 and logical_height > 0

    def transformed(p):
        return [p[0] * native_scale,
                (shear_y * p[0] + scale_y * p[1] - y_min) * native_scale]

    pivot = transformed([spec["pivot"][0] * width, spec["pivot"][1] * height])
    assert 0 <= pivot[0] <= spec["logical_width"] and 0 <= pivot[1] <= logical_height
    roundtrip_errors = []
    for source_x, source_y in [(0,0),(width,0),(width,height),(0,height),
                                (width*.27,height*.73),
                                (width*spec["pivot"][0],height*spec["pivot"][1])]:
        tx,ty = transformed([source_x,source_y])
        assert -1e-8 <= tx <= spec["logical_width"] + 1e-8
        assert -1e-8 <= ty <= logical_height + 1e-8
        u,v = tx/spec["logical_width"],ty/logical_height
        recovered_x = u*width
        recovered_y = (inverse_uv[0]*u+inverse_uv[1]*v+inverse_uv[2])*height
        roundtrip_errors.append(max(abs(recovered_x-source_x),abs(recovered_y-source_y)))
    assert max(roundtrip_errors) < 1e-8
    traces = []
    for e in edges:
        a, b = e["a"], e["b"]
        delta_x, delta_y = b[0] - a[0], b[1] - a[1]
        expected = 0 if e["family"] == "vertical" else (-TARGET if e["family"] == "up" else TARGET)
        before = 0 if not delta_x else delta_y / delta_x
        ta, tb = transformed(a), transformed(b)
        tdx, tdy = tb[0] - ta[0], tb[1] - ta[1]
        before_deviation = abs(delta_x if e["family"] == "vertical" else delta_y - expected * delta_x) * native_scale
        after_deviation = abs(tdx if e["family"] == "vertical" else tdy - expected * tdx)
        uncertainty = (2 * spec["endpoint_uncertainty_px"] * native_scale *
                       (abs(scale_y) + abs(shear_y - expected)))
        traces.append(dict(e, points_source=[a,b], points_logical=[ta,tb],
                           angle_before_degrees=90 if not delta_x else math.degrees(math.atan(before)),
                           angle_after_degrees=90 if not tdx else math.degrees(math.atan(tdy/tdx)),
                           endpoint_deviation_before_logical_pixels=before_deviation,
                           endpoint_deviation_after_logical_pixels=after_deviation,
                           endpoint_uncertainty_upper_bound_logical_pixels=uncertainty,
                           after_within_one_logical_pixel=after_deviation <= 1.000001))
        if e["fit"]:
            assert after_deviation < 1e-8
    review = [t for t in traces if not t["fit"] and t["family"] != "vertical"]
    result = dict(family=spec["family"],station=spec["station"],
                  source=source.relative_to(ROOT).as_posix(),
                  source_file=source.relative_to(ROOT).as_posix(),
                  source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                  source_canvas=[width,height],source_mode=image.mode,
                  source_dimensions=[width,height],
                  source_alpha128_bounds=list(image.getchannel("A").point(lambda a:255 if a>=128 else 0).getbbox()),
                  requested_logical_width=spec["logical_width"],
                  logical_canvas=[spec["logical_width"],logical_height],
                  source_pivot_uv=spec["pivot"],logical_pivot=pivot,
                  calibrated_pivot_uv=[pivot[0]/spec["logical_width"],pivot[1]/logical_height],
                  pivot_uv=[pivot[0]/spec["logical_width"],pivot[1]/logical_height],
                  fit_source_slopes=dict(up=up,down=down),
                  forward_affine=dict(k=shear_y,s=scale_y,min_y=y_min,
                                      unpadded_height=unpadded_height,padded_height=padded_height),
                  inverse_uv=inverse_uv,
                  projection_arithmetic_checks=dict(
                      source_corners_inside_logical_canvas=True,
                      normalized_pivot_inside_canvas=True,
                      maximum_inverse_roundtrip_error_source_pixels=max(roundtrip_errors),
                      fit_edge_error_below_one_e_minus_8_logical_pixels=True),
                  maximum_review_endpoint_deviation_logical_pixels=max((t["endpoint_deviation_after_logical_pixels"] for t in review),default=0),
                  all_review_traces_within_one_logical_pixel=all(t["after_within_one_logical_pixel"] for t in review),
                  whole_asset_angle_certified=False,
                  trace_measurements=traces)
    if "ground_landmarks" in spec:
        landmarks = {}
        for name, uv in spec["ground_landmarks"].items():
            native = transformed([uv[0]*width,uv[1]*height])
            planar = [(native[0]-pivot[0])*3,(native[1]-pivot[1])*3/TARGET]
            landmarks[name] = dict(source_uv=uv,logical_pixel=native,planar_offset_world=planar)
        result["ground_landmarks"] = landmarks
    return result


def main():
    entries=[calibrate(s) for s in SPECS]
    result=dict(schema="arcade-lobby-renderer-affine-v1",source_rasters_unchanged=True,
                camera=dict(pitch=-50,yaw=-45,roll=0,ground_slope=TARGET,ground_angle_degrees=TARGET_ANGLE),
                world_units_per_logical_pixel=3,
                forward_formula="source pixel x'=x, y'=k*x+s*y-min_y",
                inverse_formula="source_u=output_u; source_v=A*output_u+B*output_v+C",
                renderer_contract="Quantize output UV at logical_canvas pixel centers, then apply inverse_uv. Reject source UV outside [0,1] before sampling. Use point sampling and no mipmaps. Logical canvas is padded upward to whole pixels without an anisotropic fit.",
                interpretation="Two selected fit edges establish each affine correction. Separate review edges report residual disagreement. Hand-sampled endpoints have stated uncertainty. This correction preserves vertical lines; it cannot fix local non-affine drawing inconsistencies or certify unmeasured art.",
                assets=entries,entries=entries)
    (OUT/"Sprite-Calibration.json").write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
    header=["// Generated by Scripts/build_arcade_sprite_calibration.py. Do not hand edit.",
            "// Source rasters are untouched; inverse UV calibration follows square output pixels.",
            "#pragma once", "", '#include "CoreMinimal.h"', '#include "Containers/ArrayView.h"', "",
            "namespace RogueArcadeLobbyArt", "{", "struct FVisual", "{",
            "    const TCHAR* Family;", "    int32 Station;", "    FVector2D Canvas;", "    FVector2D Pivot;",
            "    FIntPoint ImportedCanvas;", "    FVector ProjectionUV;", "};", "",
            "inline TConstArrayView<FVisual> Visuals()", "{", "    static const FVisual Data[] =", "    {"]
    for e in entries:
        w,h=e["logical_canvas"]; px,py=e["pivot_uv"];sw,sh=e["source_canvas"];a,b,c=e["inverse_uv"]
        header.append(f'        {{ TEXT("{e["family"]}"), {e["station"]}, FVector2D({w}.0, {h}.0), FVector2D({px:.12f}, {py:.12f}), FIntPoint({sw}, {sh}), FVector({a:.12f}, {b:.12f}, {c:.12f}) }},')
    header += ["    };", "    return MakeArrayView(Data);", "}", "}", ""]
    (ROOT/"Source/ProjectRogue/RogueArcadeLobbyArt.h").write_text("\n".join(header),encoding="utf-8")
    print(json.dumps([dict(family=e["family"],canvas=e["logical_canvas"],pivot=e["logical_pivot"],
                           k=e["forward_affine"]["k"],s=e["forward_affine"]["s"],
                           residual=e["maximum_review_endpoint_deviation_logical_pixels"]) for e in entries],indent=2))


if __name__ == "__main__":
    main()
