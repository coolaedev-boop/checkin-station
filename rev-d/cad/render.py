"""Product renders of the Rev D case (VTK, offscreen).

Run after RevD_Case.FCMacro, from this folder:
    /Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd -c "exec(open('render.py').read())"
Writes out/render_*.png. The screen shows the firmware diagnostic screenshot from the simulator.
"""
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
shape = lambda name: doc.getObject(name).Shape

STYLE = {  # color, specular, specular power, opacity, mesh tolerance
    "Case": ((0.215, 0.222, 0.240), 0.30, 16, 1.0, 0.02),
    "Power_button": ((0.34, 0.35, 0.38), 0.45, 30, 1.0, 0.01),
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


cb = shape("Case").BoundBox
cx, cy, cz = 0.0, 0.0, (cb.ZMin + cb.ZMax) / 2
X1, Y0, Zb, Zt = cb.XMax, -cb.YMax, cb.ZMin, cb.ZMax
dev = ["Case", "Power_button", "Board_glass", "Board_usb", "Board_sd"]
devA = lambda: [actor(n) for n in dev] + [screen_actor()]
landscape_up = (-1, 0, 0)  # USB end on the left, buttons along the bottom edge

# Hero: front three-quarter, landscape, looking from below-left.
render(devA(), "render_front.png", cam_pos=(240, -150, 300), focal=(0, 0, cz),
       up=(-0.75, 0, 0.6), zoom=1.55)
# Straight-on front.
render(devA(), "render_front_flat.png", cam_pos=(0, 0, 640), focal=(0, 0, cz), up=landscape_up,
       view_angle=18, zoom=1.5, size=(1600, 900))
# USB end, showing the plug recess and lanyard eye.
render(devA(), "render_usb.png", cam_pos=(-28, Y0 - 95, cz + 45), focal=(-9, Y0, cz - 2), up=(0, 0, 1),
       view_angle=30, size=(1400, 1000))
# Side: the POWER button.
render(devA(), "render_side.png", cam_pos=(X1 + 110, 10, cz + 35), focal=(X1, 12, cz - 2), up=(0, 0, 1),
       view_angle=34, size=(1400, 1000))
# Rear: four countersunk screws into the board's standoffs.
render([actor(n) for n in dev], "render_rear.png", cam_pos=(230, -150, -320), focal=(0, 0, cz),
       up=(-0.75, 0, -0.6), zoom=1.55)
# Exploded: case, battery, board, button.
ex = [actor("Case"), actor("Battery", (0, 0, 14)), actor("Speaker", (0, 0, 14)), actor("Power_button", (16, 0, 0))]
ex += [actor(n, (0, 0, 14)) for n in ("LRA", "Haptic_driver") if doc.getObject(n)]
ex += [actor(n, (0, 0, 34)) for n in BOARD] + [screen_actor((0, 0, 34))]
render(ex, "render_exploded.png", cam_pos=(300, -200, 250), focal=(0, 0, cz + 14), up=(-0.6, 0, 0.8),
       view_angle=26, zoom=1.25, size=(1600, 1150))
# Inside: the case with the board removed, battery in its tray.
HAP = [n for n in ("LRA", "Haptic_driver") if doc.getObject(n)]
render([actor("Case"), actor("Battery"), actor("Speaker"), actor("Power_button")] + [actor(n) for n in HAP], "render_inside.png",
       cam_pos=(200, -130, 260), focal=(0, 0, cz), up=(-0.75, 0, 0.6), zoom=1.55)
# Inside, empty: pads, ribs and the grille holes.
render([actor("Case"), actor("Power_button")], "render_inside_empty.png",
       cam_pos=(200, -130, 260), focal=(0, 0, cz), up=(-0.75, 0, 0.6), zoom=1.55)
# Straight-on back: grille and logo, landscape as you'd hold it turned over.
render([actor(n) for n in dev], "render_back_flat.png", cam_pos=(0, 0, -640), focal=(0, 0, cz), up=landscape_up,
       view_angle=18, zoom=1.5, size=(1600, 900))
# Inside of the USB end: the open USB port and the hidden USB TO UART skin, seen from within.
render([actor("Case")], "render_usb_inside.png", cam_pos=(20, -10, 60), focal=(0, Y0 + 1, cz - 4),
       up=(0, 0, 1), view_angle=34, size=(1400, 1000))
# The POWER button on its own: cap (outside), flange (inside the wall), plunger (onto the switch).
bb = shape("Power_button").BoundBox
bc = ((bb.XMin + bb.XMax) / 2, (bb.YMin + bb.YMax) / 2, (bb.ZMin + bb.ZMax) / 2)
render([actor("Power_button")], "render_button.png", cam_pos=(bc[0] - 26, bc[1] - 30, bc[2] + 24), focal=bc,
       up=(0, 0, 1), view_angle=12, size=(1400, 1000))
App.closeDocument(doc.Name)

tiles = ["render_front.png", "render_usb.png", "render_side.png", "render_button.png", "render_rear.png",
         "render_exploded.png", "render_inside.png", "render_back_flat.png"]
labels = ["Front", "USB-C port and lanyard loop", "Side: POWER button only",
          "POWER button piece (printed separately)", "Rear: grille, logo, 4 x M2.5 screws", "Exploded",
          "Inside: speaker, battery, haptic LRA + driver", "Back: speaker grille and logo"]
tw, th = 800, 540
sheet = Image.new("RGB", (tw * 4, th * 2), (235, 236, 238))
draw = ImageDraw.Draw(sheet)
for i, (f, lab) in enumerate(zip(tiles, labels)):
    im = Image.open(os.path.join(OUT, f)).convert("RGB")
    im.thumbnail((tw, th), Image.LANCZOS)
    x, y = (i % 4) * tw + (tw - im.width) // 2, (i // 4) * th + (th - im.height) // 2
    sheet.paste(im, (x, y))
    draw.text(((i % 4) * tw + 14, (i // 4) * th + 10), lab, fill=(40, 42, 48))
sheet.save(os.path.join(OUT, "render_sheet.png"))
print("wrote render_sheet.png")
