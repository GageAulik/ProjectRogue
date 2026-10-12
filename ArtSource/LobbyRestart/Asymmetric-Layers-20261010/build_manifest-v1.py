from pathlib import Path
import json
ROOT=Path(__file__).parent
inventory={v["name"]:v for v in json.loads((ROOT/"Asset-Inventory.json").read_text())}
# Native art plane: 896 x 504, 3 world units per logical pixel.
# Each source PNG is immutable. Crops discard transparent padding at render time.
definitions=[
 ("Portal","Descent portal","DescentGate",85,[292,516],[.50,.88]),
 ("Quest","Achievement mirror","Quests",76,[428,404],[.50,.90]),
 ("Canopy","Dealer canopy","Dealer",83,[617,487],[.55,.88]),
 ("Library","Blessing cabinet","BlessingAltar",50,[973,408],[.50,.91]),
 ("Rack","Weapon rack","TalentShrine",66,[1167,478],[.51,.91]),
 ("Forge","Blacksmith workshop","Forge",68,[1310,641],[.50,.90]),
 ("Chest","Equipment chest","Armory",26,[1280,772],[.50,.88]),
 ("Lantern","Difficulty lantern","DifficultyLight",58,[431,687],[.58,.99]),
 ("Hearth","Campfire stones and logs","Memorial",30,[790,839],[.50,.95]),
 ("Flame","Campfire flame","Memorial",27,[790,817],[.50,1.0]),
]
layers=[]
aligned={name: name+"-Aligned.png" for name in ("Portal","Canopy","Library","Rack","Forge")}
for name,label,service,height,foot,pivot in definitions:
 filename=aligned.get(name,name+".png")
 data=inventory[filename]
 left,top,right,bottom=data["solid_bbox"]
 width=round(height*(right-left)/(bottom-top))
 size=[width,height]
 layers.append(dict(id=name,name=label,service_id=service,file=filename,
   bbox=[left,top,right-left,bottom-top],size=size,
   foot=[round(foot[0]*896/1672),round(foot[1]*504/941)],pivot=pivot,
   visible=True,world_size=[v*3 for v in size],
   source_sha256=data["sha256"]))
 # Flames sort over the logs even though their hot base is a little farther back.
 if name=="Flame": layers[-1]["zIndex"]=5500
manifest=dict(title="Asymmetric sanctuary · separate art layers",canvas=[896,504],
 background="Background.png",background_sha256=inventory["Background.png"]["sha256"],
 world_units_per_logical_pixel=3,
 camera=dict(pitch=-50,yaw=-45,ground_axis_degrees=37.45372),
 layers=layers,
 character=dict(id="Hoplite",name="Player scale reference",file="HeroSpear.png",
 crop=[178,176,189,253],size=[22.46,30.08],foot=[320,335],
 pivot=[.5410053,.9960474],visible=True,world_size=[67.38,90.24]),
 status="Art composition preview; no game import or implementation",
 review_limits=["Sprite scale is checked against current Hoplite production metadata.",
 "The images are sampled on a common native grid in the preview; source PNGs remain intact.",
 "Painted angles are visually reviewed, not certified as an exact mathematical match.",
 "Campfire flame is one static pose; animation and gameplay integration remain separate."])
(ROOT/"Layout.json").write_text(json.dumps(manifest,indent=2))
(ROOT/"manifest.js").write_text("window.LOBBY_ART = "+json.dumps(manifest,indent=2)+";\n")
print("Wrote 10 independent prop/effect layers plus unchanged player reference.")
