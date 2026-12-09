"""Rev D fit-check CAD. CadQuery 2.x. Dimensions mm; front z=0, positive z rear."""
import cadquery as cq, json, math
from pathlib import Path
ROOT=Path(__file__).parent

def rr(w,h,r,z,d,x=0,y=0):
 return cq.Workplane('XY').workplane(offset=z).rect(w,h).extrude(d).edges('|Z').fillet(r).translate((x,y,0))
def box(w,h,d,x,y,z): return cq.Workplane('XY').box(w,h,d,centered=(True,True,False)).translate((x,y,z))
def cyl(r,z,d,x,y): return cq.Workplane('XY').workplane(offset=z).center(x,y).circle(r).extrude(d)
def yhole(r,x,y,z,length): return cq.Workplane('XZ').center(x,z).circle(r).extrude(length).translate((0,y,0)) # normal -Y

def volume(o): return sum(s.Volume() for s in o.solids().vals())
def build(full):
 out=ROOT/('Intact_scanner' if full else 'Compact_transplant'); out.mkdir(exist_ok=True)
 # left display housing 138x88; right bay sized from published external bounding box or provisional module
 L=138; H=88; ly=46 if full else 0; lc=L/2; bw=86 if full else 64; bh=198 if full else H; sx=L+bw/2; sd=102 if full else 34; ld=34; seam=12; W=L+bw
 # Shared left and right front structure; stepped back for intact model.
 if full:
  outline=lambda z,d: rr(L+4,H,7,z,d,lc+2,ly).union(rr(bw+4,bh,7,z,d,sx-2,0))
 else: outline=lambda z,d: rr(W,H,7,z,d,W/2,0)
 front=outline(0,seam)
 # display glass lip: visible opening is larger than active display (110.32 x 62.28), retains glass black border
 front=front.cut(rr(125.2,69.0,2,-1,3.1,lc,ly)).cut(rr(127.7,71.5,2.5,1.25,seam,lc,ly))
 # scanner opening and recess for front insert. Full scanner cavity extends through remainder of front.
 pw=bw-6; ph=bh-8
 front=front.cut(rr(pw+.5,ph+.5,3,-.1,2.2,sx,0)).cut(rr(bw-5,bh-5,3,2.05,seam,sx,0))
 # plate mounting points along top and bottom, outside usable optical area; bosses only in front lip zone.
 # solid rails at corners, 2mm pilot holes in sidewall flange
 plate_pts=[(sx-(pw/2-3),-ph/2+3),(sx+(pw/2-3),-ph/2+3),(sx-(pw/2-3),ph/2-3),(sx+(pw/2-3),ph/2-3)]
 plate=rr(pw,ph,3,0,2,sx,0)
 # use screws into separate plate-support tabs, not scanner body; front tabs fit in cavity only at corners
 for x,y in plate_pts:
  # attach to adjacent wall, at z 2.05..5.5. full scanner envelope corners may overlap tabs; keep tabs shallow near front.
  bx=x+(-2 if x<sx else 2)
  front=front.union(box(7,7,2.7,bx,y,2.05)).cut(cyl(.95,1.8,3.3,x,y))
  plate=plate.cut(cyl(1.15,-.5,3,x,y)).cut(cyl(2.0,-.1,.75,x,y))
 # Separate optical insert, also provide undrilled optical blank (with fasteners).
 blank=plate
 winw,winh,wy=(74,65,52) if full else (45,28,-10)
 plate=plate.cut(rr(winw,winh,4,-.5,3,sx,wy))
 # left display fastening bosses in black border areas beyond glass top/bottom.
 lp=[(x,ly+y) for x in (9,L-9) for y in (-40,40)]
 for x,y in lp: front=front.union(cyl(3.15,4,8,x,y)).cut(cyl(1.55,6.5,6,x,y))
 # rear cover: cavities separated by partition, with wire bridge in wall. 
 if full:
  rear=rr(L+2,H,7,seam,ld-seam,lc+1,ly).union(rr(bw+2,bh,7,seam,sd-seam,sx-1,0))
 else: rear=outline(seam,sd-seam)
 rear=rear.cut(rr(L-5,H-5,4,seam-.1,ld-seam-2.0,lc,ly))
 # right cavity sized for intact bounding envelope with clearance; extra depth for connector / foam.
 rear=rear.cut(rr(bw-5,bh-5,3,seam-.1,sd-seam-2.0,sx,0))
 # cable passage between left/right interior (inside the shell), compact variant only necessary if transplant
 rear=rear.cut(box(12,12,8,L,ly-8,15))
 # Rear cover screws for display and scanner: scanner screws are outside bounding box using end rails.
 rp=[(sx if full else sx-20, -bh/2+3.3),(sx if full else sx-20,bh/2-3.3)]
 # front posts for rear fasteners; keep tips outside scanner clearance where possible.
 for x,y in rp:
  front=front.union(cyl(3.0,4,8,x,y)).cut(cyl(1.55,6.5,6,x,y))
 for x,y in lp:
  rear=rear.union(cyl(3.1,seam,ld-seam,x,y)).cut(cyl(1.2,seam-.2,ld-seam+.4,x,y)).cut(cyl(2.2,ld-1.3,1.5,x,y))
 for x,y in rp:
  rear=rear.union(cyl(3.0,seam,sd-seam,x,y)).cut(cyl(1.25,seam-.2,sd-seam+.4,x,y)).cut(cyl(2.2,sd-1.3,1.5,x,y))
 # external connector on LEFT edge, extension or direct access after measurements. Rounded slot along x.
 # USB port cavity intentionally separate from actual PCB connector and on rear shell z=20.
 uy=ly+9; uz=20
 # opening from X=-1 to 10 using rounded rect drawn on YZ
 port=cq.Workplane('YZ').center(uy,uz).rect(10.2,4.4).extrude(11).edges('|X').fillet(1.8).translate((-1,0,0))
 rear=rear.cut(port).cut(box(13,19,12,9.5,uy,14))
 # secondary service access to onboard USB ports from left, below charging port, with broad plug clearance
 front=front.cut(box(10,27,6,2,ly-6,6.0))
 # lanyard: thick integrated bridge with paired oval holes, pocket on inside. Below USB-C on same edge.
 # add solid anchor inside rear wall, then bore two paths; bridge is part of same shell.
 ay=ly-29; az=22
 rear=rear.union(box(8,19,10,4,ay,17))
 for dy in (-4.5,4.5):
  hole=cq.Workplane('YZ').center(ay+dy,az).circle(2.0).extrude(9).translate((-1,0,0))
  rear=rear.cut(hole)
 # internal connecting tunnel leaves outside bridge intact and isolates cord from electronics
 rear=rear.cut(box(4.5,13,5,5.3,ay,19.5))
 # latching panel-mount switch along top near right, 12.2 bore; actual switch depth unconfirmed.
 bx=96 if full else sx; by=ly+H/2 if full else H/2; bz=23
 # extra panel thickness collar on inside (not obstructing nut)
 rear=rear.cut(yhole(6.1,bx,by+1,bz,7))
 # allow 16mm flange inset 0.8mm at top surface. A flush-head panel switch remains removable.
 rear=rear.cut(yhole(8.1,bx,by+.2,bz,1.0))
 # optional original onboard momentary power access through left side panel, trim based on actual board
 front=front.cut(box(10,8,4.5,2,ly+32,7))
 # rear speaker holes & battery support guides (battery not compressed)
 for xx in range(-10,11,4):
  for yy in (-4,0,4): rear=rear.cut(cyl(.9,ld-2.2,2.5,lc+42+xx,ly-16+yy))
 for yy in (-27,27): rear=rear.union(box(54,1.3,1.5,lc-14,ly+yy,ld-3.5))
 # Retention strap slots through right rear panel, no pressure on optics/batteries.
 for xx in (-29,29) if full else (-24,24):
  rear=rear.cut(rr(3.5,18,1.5,sd-2.2,2.5,sx+xx,-25 if full else -12))
 # Rear charging/service cable pass-through for the intact scanner only; location is provisional.
 if full: rear=rear.cut(rr(16,10,2,sd-2.2,2.5,sx,-77))
 # reference envelopes (not exact connector geometry). Battery long side along X, away from switch and speaker.
 refs={'Display_glass':rr(126.9,70.7,2,1.25,2,lc,ly), 'P4_PCB':box(118.5,64.5,8.5,lc,ly,3.25), 'Battery_2500mAh':box(60,50,7.3,lc-14,ly,16), 'Fuel_gauge':box(20,20,4,lc+46,ly+16,16), 'Speaker':box(25,25,4,lc+42,ly-16,ld-6.5)}
 # switch reserved envelope includes nut, terminals. optical module box excludes top switch area.
 refs['Latching_switch_keepout']=box(16,24,16,bx,by-14.5,bz-8)
 if full: refs['NETUM_external_envelope']=box(75,175,90,sx,0,4)
 else: refs['Scanner_module_UNVERIFIED']=box(54,42,25,sx,-12,4)
 # reference only: window blank optional. clip-in foam/shims must be measured for actual scanner.
 parts={'Front_frame':front,'Rear_shell':rear,'Scanner_window_insert':plate,'Scanner_blank_insert':blank}
 # Lanyard test coupon: cross-section through side of anchor, print for cord trial if useful.
 for name,o in parts.items():
  if not o.val().isValid() or len(o.solids().vals())!=1: raise RuntimeError((name,len(o.solids().vals()),o.val().isValid()))
  cq.exporters.export(o,str(out/(name+'.step')))
  st=o.rotate((0,0,0),(1,0,0),180).translate((0,0,sd)) if name=='Rear_shell' else o
  # normalize printing position and bed height
  bb=st.val().BoundingBox(); st=st.translate((-(bb.xmin+bb.xmax)/2,-(bb.ymin+bb.ymax)/2,-bb.zmin))
  cq.exporters.export(st,str(out/(name+'.stl')),tolerance=.08,angularTolerance=.12)
 asm=cq.Assembly(name='Rev_D_intact' if full else 'Rev_D_compact')
 for n,o in parts.items():
  if n!='Scanner_blank_insert': asm.add(o,name=n,color=cq.Color(.16,.17,.19) if n!='Scanner_window_insert' else cq.Color(.25,.26,.28))
 for n,o in refs.items():
  asm.add(o,name=n,color=cq.Color(.1,.35,.45,.35)); cq.exporters.export(o,str(out/(n+'_reference.step')))
 asm.save(str(out/'Assembly.step'))
 report={'variant':'intact' if full else 'compact','overall_mm':[W,bh,sd],'parts':{n:{'valid':o.val().isValid(),'solids':len(o.solids().vals()),'volume_mm3':round(volume(o),2)} for n,o in parts.items()},'envelope_intersections_mm3':{n:{p:round(volume(o.intersect(v)),3) for p,v in parts.items() if p!='Scanner_blank_insert'} for n,o in refs.items()},'reference_pair_intersections_mm3':{a+' / '+b:round(volume(refs[a].intersect(refs[b])),3) for i,a in enumerate(refs) for b in list(refs)[i+1:] if volume(refs[a].intersect(refs[b]))>0.001},'part_pair_intersections_mm3':{a+' / '+b:round(volume(parts[a].intersect(parts[b])),3) for i,a in enumerate(list(parts)[:3]) for b in list(parts)[:3][i+1:]},'note':'Envelope intersections only; no physical fit guarantee.'}
 (out/'validation.json').write_text(json.dumps(report,indent=2)); print(json.dumps(report,indent=2),flush=True)
 return out
if __name__=='__main__':
 for full in (False,True): build(full)
