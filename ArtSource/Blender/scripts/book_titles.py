"""책등 제목 무늬 만들기 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/book_titles.py

산출물: ArtSource/Blender/textures/book_titles.png (흰 글자, 검은 바탕). 가로 COLS x 세로 ROWS 칸이고
한 칸이 책등의 CELL(m) 크기. furniture_mats.py의 book()이 책마다 한 칸을 골라 박이나 잉크로 찍는다.
제목과 지은이는 모두 지어낸 것 (실제 책의 제목·상표를 쓰지 않음).
"""
import math, os

import bpy

OUT = "D:/unreal/Streaming24/ArtSource/Blender/textures/book_titles.png"
COLS, ROWS, CELL = 18, 3, (0.022, 0.134)
FONTS = [("georgiab.ttf", 1.0, False), ("timesbd.ttf", 1.1, True), ("framd.ttf", 0.98, True), ("constan.ttf", 1.06, False),
         ("timesbi.ttf", 1.14, False), ("georgia.ttf", 1.0, True)]
BOOKS = """Letters to the Pines|Hollis Verne;A Quiet Weather|M. Aldren;Birds at the Sill|Orla Tamsin;Night Radio|J. Corwick;
The Slow Kettle|Ines Maro;Lanterns North|P. Haldane;Maps of Small Rivers|T. Okuma;Dust and Vinyl|Rae Lindqvist;
Embers|Colm Darrow;The Long Porch|E. Whitlow;Counting Stars|Nadia Fenn;Moss|Yuri Sald;
A Field of Static|D. Marlowe;The Tin Greenhouse|Ada Quill;Winter Orchard|S. Brandt;Tidewater Hours|L. Emmerich;
Woodsmoke|Ansel Reyd;The Paper Boat|Mina Sorel;Low Tide Songs|K. Ferrow;Hemlock Road|B. Ashgrove;
Fieldnotes on Rain|Tove Hald;The Glass Pond|R. Imari;Old Snow|G. Pellam;Moth Light|Iris Vane;
The Clockmaker's Dog|Otto Brill;Seven Kettles|H. Marrin;Harbor Without Boats|N. Costell;A Study in Ferns|Prof. Undine;
The Last Cassette|Wes Tallow;Salt Bread|Lucia Orme;Owls of the Valley|F. Hartsel;Gentle Machines|A. Novak;
Autumn Ledger|C. Winslet;The Borrowed Coat|Edda Moor;Kindling|T. Bracken;Blue Hour|Sena Ryu;
Songs for Nobody|Theo Lark;The Cedar Room|V. Hollin;Half a Moon|Petra Lyle;Quiet Engines|M. Osgood;
Letters Unsent|J. Averill;Stone Soup Years|D. Kessel;The Far Meadow|Willa Dane;Brook Trout|H. Stanner;
Nocturnes|Emil Karst;The Weather Keeper|S. Ondine;Wild Honey|Rosa Tennet;Paper Lanterns|Jun Asari;
Under the Eaves|C. Morrow;A Lamp in the Fog|P. Eddery;Rook and Rye|L. Hatch;The Patient Garden|Una Brisk;
Northbound|G. Tarrow;Small Fires|Cleo Marsh"""


def text(body, font, size, x, y, limit):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.font, cu.size = body, font, size
    cu.align_x, cu.align_y = "CENTER", "CENTER"
    o = bpy.data.objects.new("t", cu)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    o.scale = (min(1.0, limit / max(o.dimensions.x, 1e-6)),) * 3
    o.rotation_euler = (0, 0, -math.pi / 2)              #위에서 아래로 읽음
    o.location = (x, y, 0)
    cu.materials.append(ink)


def bar(x, y, w, h):
    me = bpy.data.meshes.new("b")
    me.from_pydata([(x - w / 2, y - h / 2, 0), (x + w / 2, y - h / 2, 0), (x + w / 2, y + h / 2, 0), (x - w / 2, y + h / 2, 0)], [], [(0, 1, 2, 3)])
    me.materials.append(ink)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("b", me))


bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
ink = bpy.data.materials.new("ink")
ink.use_nodes = True
nt = ink.node_tree
nt.nodes.clear()
em, out = nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeOutputMaterial")
em.inputs["Color"].default_value = (1, 1, 1, 1)
nt.links.new(em.outputs[0], out.inputs["Surface"])
fonts = [(bpy.data.fonts.load("C:/Windows/Fonts/" + f), s, up) for f, s, up in FONTS]
books = [b.strip().split("|") for b in BOOKS.replace("\n", "").split(";")]
assert len(books) == COLS * ROWS, len(books)
S = 100.0                                                #m → 장면 단위
cw, ch = CELL[0] * S, CELL[1] * S

for i, (title, author) in enumerate(books):
    f, scale, upper = fonts[(i * 5 + i // 6) % len(fonts)]
    x, y = (i % COLS + 0.5) * cw, (i // COLS + 0.5) * ch
    text(title.upper() if upper else title, f, 1.35 * scale, x, y + 0.17 * ch, 0.60 * ch)
    text(author, f, 0.72, x, y - 0.27 * ch, 0.24 * ch)

    if i % 3 == 0:
        bar(x, y - 0.143 * ch, 1.1, 0.07)

    if i % 4 != 1:
        bar(x, y - 0.46 * ch, 0.55, 0.55)

cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = "ORTHO"
W, H = cw * COLS, ch * ROWS
sc.render.resolution_x, sc.render.resolution_y = 2048, round(2048 * H / W)
cam.data.ortho_scale = max(W, H)
cam.location = (W / 2, H / 2, 10)
sc.render.engine = "CYCLES"
sc.cycles.samples = 32
sc.cycles.use_denoising = False
sc.view_settings.view_transform = "Standard"
sc.render.image_settings.color_mode = "BW"
os.makedirs(os.path.dirname(OUT), exist_ok=True)
sc.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("TITLES", sc.render.resolution_x, sc.render.resolution_y)
