"""Product renders of the Rev D case (VTK, offscreen).

Run after RevD_Case.FCMacro, from this folder:
    /Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd -c "exec(open('render.py').read())"
Writes out/render_*.png. The screen shows the firmware diagnostic screenshot from the simulator.
The case is drawn two-tone (white back half, red front half) at the split recorded in validation.json.
"""
import json
import os

import FreeCAD as App
import MeshPart
import vtk
from PIL import Image, ImageDraw

HERE = os.getcwd()
OUT = os.path.join(HERE, "out")
SCREEN_PNG = os.path.join(HERE, "..", "simulator", "build", "diagnostic.png")
if not os.path.exists(SCREEN_PNG):
    SCREEN_PNG = os.path.join(HERE, "diagnostic.png")
SS = 2  # supersampling factor

doc = App.openDocument(os.path.join(OUT, "RevD_Case.FCStd"))
DERIVED = {}
shape = lambda name: DERIVED[name] if name in DERIVED else doc.getObject(name).Shape

# Two-tone PLA: split each case at the colour-change height.
import Part
from FreeCAD import Vector as V
SPLIT = json.load(open(os.path.join(OUT, "validation.json")))["two_tone"]["split_z"]
for _n, _sfx in (("Case", ""), ("Case_NoCam", "_nocam")):
    if doc.getObject(_n):
        _c = doc.getObject(_n).Shape
        DERIVED["Case_red" + _sfx] = _c.common(Part.makeBox(400, 400, 200, V(-200, -200, SPLIT)))
        DERIVED["Case_white" + _sfx] = _c.common(Part.makeBox(400, 400, 200, V(-200, -200, SPLIT - 200)))
HAS_BUMPER = doc.getObject("Bumper") is not None

STYLE = {  # color, specular, specular power, opacity, mesh tolerance
    "Camera": ((0.085, 0.095, 0.11), 0.65, 28, 1.0, 0.02),
    "Camera_window": ((0.27, 0.35, 0.42), 0.8, 45, 0.28, 0.02),
    "Case_red": ((0.68, 0.11, 0.07), 0.16, 12, 1.0, 0.02),        # Bambu PLA Basic red, matte
    "Case_white": ((0.93, 0.93, 0.92), 0.14, 12, 1.0, 0.02),      # Bambu PLA Basic white, matte
    "Bumper": ((0.095, 0.095, 0.105), 0.22, 9, 1.0, 0.02),        # TPU black, satin (as printed, plug open)
    "Bumper_body": ((0.095, 0.095, 0.105), 0.22, 9, 1.0, 0.02),   # same bumper, plug folded shut:
    "Usb_plug": ((0.11, 0.11, 0.12), 0.25, 9, 1.0, 0.02),         # the plug in its closed position
    "Power_button": ((0.93, 0.93, 0.92), 0.16, 12, 1.0, 0.01),
    "Board_glass": ((0.012, 0.014, 0.018), 0.9, 90, 1.0, 0.02),
    "Board_lcd": ((0.55, 0.57, 0.60), 0.6, 40, 1.0, 0.05),
    "Board_pcb": ((0.07, 0.20, 0.46), 0.3, 30, 1.0, 0.05),
    "Board_parts": ((0.20, 0.21, 0.23), 0.4, 30, 1.0, 0.05),
    "Board_header": ((0.05, 0.05, 0.05), 0.4, 30, 1.0, 0.05),
    "Board_usb": ((0.78, 0.79, 0.81), 0.9, 80, 1.0, 0.02),
    "Board_keys": ((0.80, 0.80, 0.82), 0.8, 60, 1.0, 0.02),
    "Board_sd": ((0.72, 0.73, 0.75), 0.8, 60, 1.0, 0.05),
    "Board_standoffs": ((0.80, 0.70, 0.45), 0.9, 70, 1.0, 0.05),
    "Board_batconn": ((0.90, 0.88, 0.82), 0.3, 20, 1.0, 0.05),
    "Board_spkconn": ((0.90, 0.88, 0.82), 0.3, 20, 1.0, 0.05),
    "Speaker": ((0.09, 0.09, 0.10), 0.25, 20, 1.0, 0.05),
    "LRA": ((0.78, 0.62, 0.30), 0.8, 60, 1.0, 0.03),
    "Haptic_driver": ((0.08, 0.30, 0.62), 0.3, 30, 1.0, 0.05),
    "Battery": ((0.70, 0.71, 0.73), 0.8, 50, 1.0, 0.05),
}
STYLE["Case_red_nocam"], STYLE["Case_white_nocam"] = STYLE["Case_red"], STYLE["Case_white"]
BOARD = ["Board_glass", "Board_lcd", "Board_pcb", "Board_parts", "Board_header", "Board_usb", "Board_keys",
         "Board_sd", "Board_standoffs", "Board_batconn", "Board_spkconn"]


def polydata(shp, tol):
    mesh = MeshPart.meshFromShape(Shape=shp, LinearDeflection=tol, AngularDeflection=0.1)
    pts, faces = mesh.Topology
    vp = vtk.vtkPoints()
    for p in pts:
        vp.InsertNextPoint(p.x, p.y, p.z)
    cells = vtk.vtkCellArray()
    for f in faces:
        cells.InsertNextCell(3)
        for i in f:
            cells.InsertCellPoint(i)
    pd = vtk.vtkPolyData()
    pd.SetPoints(vp)
    pd.SetPolys(cells)
    nf = vtk.vtkPolyDataNormals()
    nf.SetInputData(pd)
    nf.SetFeatureAngle(32)
    nf.SplittingOn()
    nf.ConsistencyOn()
    nf.AutoOrientNormalsOn()
    nf.Update()
    return nf.GetOutput()


CACHE = {}


def actor(name, offset=(0, 0, 0)):
    color, spec, power, opacity, tol = STYLE[name]
    if name not in CACHE:
        CACHE[name] = polydata(shape(name), tol)
    m = vtk.vtkPolyDataMapper()
    m.SetInputData(CACHE[name])
    a = vtk.vtkActor()
    a.SetMapper(m)
    pr = a.GetProperty()
    pr.SetColor(*color)
    pr.SetInterpolationToPhong()
    pr.SetAmbient(0.12)
    pr.SetDiffuse(0.85)
    pr.SetSpecular(spec)
    pr.SetSpecularPower(power)
    pr.SetOpacity(opacity)
    a.SetPosition(*offset)
    return a


def active_area():
    """The active-area rectangle drawn on the glass face in the vendor model."""
    g = shape("Board_glass")
    top = g.BoundBox.ZMax
    edges = [e for e in g.Edges if abs(e.BoundBox.ZMin - top) < 1e-4 and abs(e.BoundBox.ZMax - top) < 1e-4
             and any(abs(e.Length - L) < 0.05 for L in (110.32, 62.28))]
    xs = [v for e in edges for v in (e.BoundBox.XMin, e.BoundBox.XMax)]
    ys = [v for e in edges for v in (e.BoundBox.YMin, e.BoundBox.YMax)]
    return min(xs), max(xs), min(ys), max(ys), top


def screen_actor(offset=(0, 0, 0)):
    """Lit screen, landscape with the USB end on the left: image right = +Y, image up = -X."""
    x0, x1, y0, y1, z = active_area()
    z += 0.02
    plane = vtk.vtkPlaneSource()
    plane.SetOrigin(x1, y0, z)   # image bottom-left
    plane.SetPoint1(x1, y1, z)   # image bottom-right
    plane.SetPoint2(x0, y0, z)   # image top-left
    m = vtk.vtkPolyDataMapper()
    m.SetInputConnection(plane.GetOutputPort())
    a = vtk.vtkActor()
    a.SetMapper(m)
    if os.path.exists(SCREEN_PNG):
        r = vtk.vtkPNGReader()
        r.SetFileName(SCREEN_PNG)
        t = vtk.vtkTexture()
        t.SetInputConnection(r.GetOutputPort())
        t.InterpolateOn()
        a.SetTexture(t)
        a.GetProperty().SetColor(1, 1, 1)
    else:
        a.GetProperty().SetColor(0.1, 0.12, 0.2)
    pr = a.GetProperty()
    pr.SetAmbient(0.95)
    pr.SetDiffuse(0.1)
    pr.SetSpecular(0.35)
    pr.SetSpecularPower(80)
    a.SetPosition(*offset)
    return a


def render(actors, fname, cam_pos, focal, up, size=(1600, 1000), view_angle=22, zoom=1.0):
    ren = vtk.vtkRenderer()
    ren.GradientBackgroundOn()
    ren.SetBackground(0.80, 0.81, 0.83)
    ren.SetBackground2(0.97, 0.97, 0.98)
    for a in actors:
        ren.AddActor(a)
    kit = vtk.vtkLightKit()
    kit.SetKeyLightIntensity(0.95)
    kit.SetKeyToFillRatio(2.6)
    kit.SetKeyToBackRatio(2.8)
    kit.AddLightsToRenderer(ren)
    try:
        ren.UseSSAOOn()
        ren.SetSSAORadius(4.0)
        ren.SetSSAOBias(0.05)
        ren.SetSSAOKernelSize(128)
    except AttributeError:
        pass
    cam = ren.GetActiveCamera()
    cam.SetPosition(*cam_pos)
    cam.SetFocalPoint(*focal)
    cam.SetViewUp(*up)
    cam.SetViewAngle(view_angle)
    cam.Zoom(zoom)
    ren.ResetCameraClippingRange()
    win = vtk.vtkRenderWindow()
    win.SetOffScreenRendering(1)
    win.AddRenderer(ren)
    win.SetSize(size[0] * SS, size[1] * SS)
    win.Render()
    grab = vtk.vtkWindowToImageFilter()
    grab.SetInput(win)
    grab.ReadFrontBufferOff()
    grab.Update()
    tmp = os.path.join(OUT, "_tmp.png")
    wr = vtk.vtkPNGWriter()
    wr.SetFileName(tmp)
    wr.SetInputConnection(grab.GetOutputPort())
    wr.Write()
    win.Finalize()
    img = Image.open(tmp).convert("RGB").resize(size, Image.LANCZOS)
    os.remove(tmp)
    img.save(os.path.join(OUT, fname))
    print("wrote", fname)


cb = shape("Case").optimalBoundingBox()
cx, cy, cz = 0.0, 0.0, (cb.ZMin + cb.ZMax) / 2
X1, Y0, Zb, Zt = cb.XMax, -cb.YMax, cb.ZMin, cb.ZMax
CASE = ["Case_red", "Case_white"]
dev = ["Camera", "Camera_window"] + CASE + ["Power_button", "Board_glass", "Board_usb", "Board_sd"]
devA = lambda extra=(): [actor(n) for n in dev + list(extra)] + [screen_actor()]
BUMP = (["Bumper_body", "Usb_plug"] if doc.getObject("Usb_plug") else ["Bumper"]) if HAS_BUMPER else []
landscape_up = (-1, 0, 0)  # USB end on the left, buttons along the bottom edge
HERO_F = dict(cam_pos=(240, -150, 300), focal=(0, 0, cz), up=(-0.75, 0, 0.6), zoom=1.45)
HERO_R = dict(cam_pos=(230, -150, -320), focal=(0, 0, cz), up=(-0.75, 0, -0.6), zoom=1.45)

# With the bumper: the product shots.
render(devA(BUMP), "render_front.png", **HERO_F)
render([actor(n) for n in dev + BUMP], "render_rear.png", **HERO_R)
render(devA(BUMP), "render_front_flat.png", cam_pos=(0, 0, 640), focal=(0, 0, cz), up=landscape_up,
       view_angle=18, zoom=1.45, size=(1600, 900))
render([actor(n) for n in dev + BUMP], "render_back_flat.png", cam_pos=(0, 0, -640), focal=(0, 0, cz), up=landscape_up,
       view_angle=18, zoom=1.45, size=(1600, 900))
render(devA(BUMP), "render_usb.png", cam_pos=(-34, Y0 - 100, cz + 48), focal=(-9, Y0, cz - 2), up=(0, 0, 1),
       view_angle=30, size=(1400, 1000))
if HAS_BUMPER:
    # As printed: the dust plug lies open on its strap, ready to fold up into the port.
    render(devA(["Bumper"]), "render_usb_open.png", cam_pos=(-75, Y0 - 105, cz + 62), focal=(-9, Y0 - 10, Zb),
           up=(0, 0, 1), view_angle=30, size=(1400, 1000))
render(devA(BUMP), "render_side.png", cam_pos=(X1 + 110, 10, cz + 40), focal=(X1, 12, cz - 2), up=(0, 0, 1),
       view_angle=36, size=(1400, 1000))
# Grips: the far-end corner, with the end pad, a corner pad, the POWER pad and the long-side pad.
render(devA(BUMP), "render_grips.png", cam_pos=(X1 + 105, cb.YMax + 80, cz + 45), focal=(X1 - 4, 28, cz - 3),
       up=(0, 0, 1), view_angle=27, size=(1400, 1000))
# The case alone: two-tone PLA.
render(devA(), "render_case_front.png", **HERO_F)
render([actor(n) for n in dev], "render_case_rear.png", **HERO_R)
# The no-camera case: plain back, same bumper.
if "Case_red_nocam" in DERIVED:
    dev_nc = ["Case_red_nocam", "Case_white_nocam", "Power_button", "Board_glass", "Board_usb", "Board_sd"]
    render([actor(n) for n in dev_nc], "render_case_rear_nocam.png", **HERO_R)
    render([actor(n) for n in dev_nc + BUMP], "render_rear_nocam.png", **HERO_R)
render(devA(), "render_case_side.png", cam_pos=(X1 + 110, 10, cz + 40), focal=(X1, 12, cz - 2), up=(0, 0, 1),
       view_angle=36, size=(1400, 1000))
# The bumper on its own, opening up: lip, corner air pockets, POWER pocket.
if HAS_BUMPER:
    render([actor("Bumper")], "render_bumper.png", cam_pos=(-210, -140, 260), focal=(0, 0, cz), up=(0.75, 0, 0.6),
           zoom=1.45)
    # Section through the POWER key: bumper pad, membrane, case button, switch.
    bb = shape("Power_button").BoundBox
    yk = (bb.YMin + bb.YMax) / 2
    half = Part.makeBox(200, 200, 200, V(-100, yk, -100))
    for n in ("Bumper", "Power_button", "Case_red", "Case_white", "Board_keys", "Board_pcb", "Board_glass", "Board_lcd"):
        DERIVED[n + "_cut"] = shape(n).common(half)
        STYLE[n + "_cut"] = STYLE[n]
    render([actor(n + "_cut") for n in ("Bumper", "Power_button", "Case_red", "Case_white", "Board_keys", "Board_pcb",
                                        "Board_glass", "Board_lcd")],
           "render_button_section.png", cam_pos=(bb.XMax - 4, yk - 70, -5.5 + 6), focal=(bb.XMax - 4, yk, -5.5),
           up=(0, 0, 1), view_angle=16, size=(1400, 1000))
# Exploded: bumper, case, insides, board.
ex = [actor(n) for n in CASE] + [actor("Power_button", (16, 0, 0))]
ex += [actor(n, (0, 0, 16)) for n in ("Battery", "Speaker", "LRA", "Haptic_driver", "Camera", "Camera_window") if doc.getObject(n)]
ex += [actor(n, (0, 0, 38)) for n in BOARD] + [screen_actor((0, 0, 38))]
ex += [actor(n, (0, 0, -34)) for n in BUMP]
render(ex, "render_exploded.png", cam_pos=(300, -200, 250), focal=(0, 0, cz + 4), up=(-0.6, 0, 0.8),
       view_angle=30, zoom=1.15, size=(1600, 1150))
# Inside: the case with the board removed, battery in its tray.
HAP = [n for n in ("LRA", "Haptic_driver", "Camera", "Camera_window") if doc.getObject(n)]
render([actor(n) for n in CASE] + [actor("Battery"), actor("Speaker"), actor("Power_button")] + [actor(n) for n in HAP],
       "render_inside.png", cam_pos=(200, -130, 260), focal=(0, 0, cz), up=(-0.75, 0, 0.6), zoom=1.55)
render([actor(n) for n in CASE] + [actor("Power_button")], "render_inside_empty.png",
       cam_pos=(200, -130, 260), focal=(0, 0, cz), up=(-0.75, 0, 0.6), zoom=1.55)
render([actor(n) for n in CASE], "render_usb_inside.png", cam_pos=(20, -10, 60), focal=(0, Y0 + 1, cz - 4),
       up=(0, 0, 1), view_angle=34, size=(1400, 1000))
# The POWER button in its holder, board out: cap in the wall, spring arm, anchor down in its slot.
render([actor(n) for n in CASE] + [actor("Power_button")], "render_button_holder.png",
       cam_pos=(-2, 14, 30), focal=(33, 44, -9), up=(0, 0, 1), view_angle=34, size=(1400, 1000))
# Section across the long side: bumper lip over the chamfered rim and onto the glass.
cut = Part.makeBox(200, 100, 200, V(-100, 0, -100))
for n in ("Bumper_body" if doc.getObject("Bumper_body") else "Bumper", "Case_red", "Case_white", "Board_glass", "Board_lcd", "Board_pcb"):
    if doc.getObject(n) or n in DERIVED:
        DERIVED[n + "_ysec"] = shape(n).common(cut)
        STYLE[n + "_ysec"] = STYLE[n]
render([actor(n) for n in DERIVED if n.endswith("_ysec")], "render_lip_section.png",
       cam_pos=(34, -70, 6), focal=(34, 0, 1.5), up=(0, 0, 1), view_angle=9, size=(1400, 1000))
# The LED cup at the USB end, board out.
render([actor(n) for n in CASE], "render_led_cup.png", cam_pos=(-2, -20, 30), focal=(-19.8, -61, -10), up=(0, 0, 1),
       view_angle=30, size=(1400, 1000))
bb = shape("Power_button").BoundBox
bc = ((bb.XMin + bb.XMax) / 2, (bb.YMin + bb.YMax) / 2, (bb.ZMin + bb.ZMax) / 2)
render([actor("Power_button")], "render_button.png", cam_pos=(bc[0] - 26, bc[1] - 30, bc[2] + 24), focal=bc,
       up=(0, 0, 1), view_angle=12, size=(1400, 1000))
App.closeDocument(doc.Name)

tiles = [("render_front.png", "With bumper: black TPU, screen 2 mm below the lip"),
         ("render_rear.png", "Back window: logo, camera, grille; band hides the screws"),
         ("render_button_holder.png", "POWER button held by its spring arm, board out"),
         ("render_button_section.png", "Section: pad > membrane > PLA key > switch"),
         ("render_lip_section.png", "Bumper lip over the rim and onto the glass edge"),
         ("render_case_rear.png", "Case alone: white back half, centred logo"),
         ("render_usb.png", "USB-C dust plug shut, flush in the bumper"),
         ("render_usb_open.png", "Plug open: tethered strap, printed flat with the bumper")]
tw, th = 800, 540
sheet = Image.new("RGB", (tw * 4, th * 2), (235, 236, 238))
draw = ImageDraw.Draw(sheet)
for i, (f, lab) in enumerate(tiles):
    if not os.path.exists(os.path.join(OUT, f)):
        continue
    im = Image.open(os.path.join(OUT, f)).convert("RGB")
    im.thumbnail((tw, th), Image.LANCZOS)
    x, y = (i % 4) * tw + (tw - im.width) // 2, (i // 4) * th + (th - im.height) // 2
    sheet.paste(im, (x, y))
    draw.text(((i % 4) * tw + 14, (i // 4) * th + 10), lab, fill=(40, 42, 48))
sheet.save(os.path.join(OUT, "render_sheet.png"))
print("wrote render_sheet.png")
