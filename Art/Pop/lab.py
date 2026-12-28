"""Remote cinematic set and field sensors. UE position = (X, -Y, Z)."""
from pathlib import Path
script=Path(__file__).with_name('workshop.py')
exec(compile(script.read_text(encoding='utf-8').split('# A salvaged parcel')[0],str(script),'exec'))

# Clean-room suspended floor, ceiling baffles and curved cable channels.
for x in range(-4,5):
    for y in range(-4,5):
        pad('Indigo',(x*94,y*94,-3.2),(93.7,93.7,6),.6,n=1)
        pad('Night',(x*94,y*94,326),(93.6,93.6,10),1,n=1)
        if x%3==0 and y%2==0:
            pad('Wire',(x*94,y*94,320),(82,39,4),1,n=1)
            for i in range(-1,2):pad('Beacon',(x*94,y*94+i*11,317),(74,8,3),.7,n=1)
disc('Tape',(0,0,-.25),42,1,identity,80)
for r,m in [(39,'Wire'),(35,'Honey'),(33,'Azure')]:
    ring(m,(0,0,.27),r,.43,identity,80)
for k in range(75):
    angle=tau*k/75
    pad('Honey',(37*cos(angle),37*sin(angle),.29),(2.2 if k%5==0 else .94,.43,.25),.11,R(angle),1)
left=R(-pi/2)@rx
for i in range(4):
    rot=R(i*pi/2)
    for k in range(-4,5):
        def local(x,y,z):return rot@Vector((x,y,z))
        def face(m,x,y,z,w,d,h,b=.45):pad(m,local(x,y,z),(w,d,h),b,rot,1)
        mid=k*94
        face('Night',mid,395,161,95,9,323)
        face('Indigo',mid,389,166,92,8,294)
        face('Wire',mid,382,78,93,6,3)
        face('Wire',mid,382,274,93,6,3)
        for z in [34,44,54,64]:face('Night',mid,384,z,78,4,3)
        if k%3!=1:
            face('Tape',mid,379,187,84,13,121,2)
            face('Teal',mid,371,194,71,3,94)
            for j in range(3):
                face('Night',mid,367,165+j*27,67,6,20)
                for n in range(11):
                    face('Wire',mid+5*n-6,363,165+j*27,1,2,14)
                for n in range(3):
                    face(['Azure','Vermilion','Beacon'][(n+j+i)%3],mid-27+n*4,363,165+j*27,2,2,3)
        else:
            face('Beacon',mid-29,379,173,4,2,175)
            label('0'+str(i+1),local(mid+8,381,209),35,'Ivory',rot@rx)
            for j in range(5):face('Honey',mid+10,378,179-6*j,55-j*5,3,2)
        if k%2==0:
            for j in range(3):
                x=mid+32+j*9
                sweep('Wire' if j else 'Honey',[local(x,381,0),local(x,378,82),local(x,354,102),
                    local(x,349,273),local(x,332,298),local(x,310,308)],3.2,10)
# Superconducting coil; controls align with AIntroStudio::Emitter.
center=Vector((122,22,119))
for d,r,w,m in [(19,104,9,'Night'),(9,101,8,'Wire'),(-5,104,6,'Honey'),
                (-11,100,4,'Teal'),(-18,97,2,'Azure'),(-8,92,2,'Honey')]:
    ring(m,center+Vector((d,0,0)),r,w,ry,104,10)
for j in range(12):
    angle=j*tau/12
    rot=Matrix.Rotation(angle,3,'X')
    target=center+rot@Vector((0,0,104))
    pad('Teal',target,(38,32,24),3.4,rot)
    for k in range(-3,4):
        contour('Honey',target+rot@Vector((0,k*3.76,0)),40,27,4,1.55,rot,4)
    for b in (-1,1):
        disc('Wire',target+rot@Vector((-20,b*14,0)),2.8,5,ry,10)
        disc('Beacon',target+rot@Vector((-23,b*14,0)),1.6,1,ry,10)
    pad('Azure',target+rot@Vector((-22,0,-10)),(2,14,1.74),.4,rot,1)
for j in (-1,1):
    y=22+88*j
    pad('Night',(122,y,11),(89,49,22),5)
    pad('Teal',(122,y,43),(38,30,67),4)
    for x in (-1,1):
        pad('Wire',(122+13*x,y,47),(3,25,67),1)
        for k in range(4):disc('Honey',(122+13*x,y-13,27+k*12),2,4,rx,10)
    for k in range(3):
        sweep(['Wire','Tape','Honey'][k],[(123,y,16),(174,y,13),(201,y,5),
            (224,y+8*j,4),(236,y+22*j,4),(236,y+85*j,4),(260,y+126*j+k*8,4),
            (307,y+129*j+k*8,4),(325,y+126*j+k*8,19),(325,y+126*j+k*8,110)],2.5+k*.3,10)
# Receiving station, 2.48 m from the launch circle through the central coil.
# Flush rails with brass links and matched platform engineering numbers
# let the viewer follow the intended path before the transfer goes wrong.
station=Vector((244,44,0))
disc('Wire',station+Vector((0,0,.1)),45,1.2,identity,92)
disc('Tape',station+Vector((0,0,.63)),42,1.1,identity,92)
for r,m in [(41,'Honey'),(38,'Azure'),(31,'Wire')]:
    ring(m,station+Vector((0,0,1.12)),r,.65,identity,92)
for offset,number in [(Vector((0,0,0)),'01'),(station,'02')]:
    for i in range(12):
        turn=R(i*tau/12)
        pad('Wire',offset+turn@Vector((49,0,.2)),(7.7,11,1.13),.6,turn,1)
        pad('Azure' if number=='01' else 'Beacon',offset+turn@Vector((49,0,1)),(2,6,.61),.3,turn,1)
    for angle in [-1.,1.]:
        p=offset+Vector((0,angle*71,.06))
        pad('Tape',p,(36,21,.65),.2)
        label(number,p+Vector((0,0,.57)),18,'Ivory',R(pi if angle>0 else 0))
bearing=R(.17841)
for s in [-1,1]:
    pad('Tape',bearing@Vector((124,s*16,.13)),(141,6,.71),.21,bearing)
    for step in range(18):
        pad('Honey',bearing@Vector((57+8*step,s*16,.58)),(5,3.6,.71),.21,bearing,1)
for step in range(6):
    for s in [-1,1]:
        pad('Azure',bearing@Vector((70+21*step,s*4,.12)),(11,2,.77),.14,bearing@R(-s*.8),1)
# Safeguards at the destination. A second set of optical gates is lined
# up with the first. The walkway between the two circles remains clear.
for side in (-1,1):
    base=station+Vector((0,side*66,0))
    pad('Wire',base+Vector((0,0,4)),(26,22,8),3)
    pad('Teal',base+Vector((0,0,67)),(12,10,125),2.4)
    pad('Tape',base+Vector((0,0,126)),(16,14,17),2.2)
    disc('Honey',base+Vector((0,-side*8,126)),5,4,rx)
    disc('Beacon',base+Vector((0,-side*10,126)),3.8,1.4,rx)
    for k in range(9):
        pad('Azure' if k%3==0 else 'Wire',base+Vector((0,-side*5.2,18+11*k)),(8,1,3),.42)
    sweep('Tape',[base+Vector((7,0,4)),base+Vector((28,0,2)),base+Vector((30,side*57,2)),
        base+Vector((56,side*74,2)),base+Vector((80,side*74,2)),base+Vector((80,side*74,118))],1.26)
# Four articulated inspection heads, warning placards, cabling and a raised
# lighting rail around the coil. Open on the camera-facing side.
for cx in (-37,283):
    for cy in (-86,126):
        pad('Tape',(cx,cy,299),(46,34,43),5)
        pad('Wire',(cx,cy,279),(29,29,12),2)
        disc('Teal',(cx,cy,268),16,14,identity,36)
        disc('Honey',(cx,cy,260),11,6,identity,36)
        disc('Beacon',(cx,cy,256),9,4,identity,36)
        sweep('Tape',[(cx,cy+7,266),(cx,cy+19,267),(cx,cy+28,281),(cx,cy+28,318)],1.4)
for cy in (-141,186):
    pad('Wire',(123,cy,308),(383,26,25),2)
    pad('Teal',(123,cy,296),(378,22,5),1)
    for k in range(11):pad('Beacon',(-44+k*33,cy,293),(30,13,2),.65)
for side in [-1,1]:
    label('ПЕРЕНОС', (122,22+163*side,.31),17,'Ivory',R(pi if side>0 else 0))
    for j in [-1,1]:
        for k in range(6):
            pad('Honey',(122+j*(65+8*k),22+163*side,.18),(5,14,.36),.1,R(j*.5),1)
# Optical ruler and subject calibration stripes.
pad('Night',(50,100,100),(7,28,202),1.4)
for j in range(41):
    z=5*j
    pad('Ivory',(46,109-(j%2==0)*1.5,z),(1,4+(j%2==0)*3,.52),0)
    if j%4==0:label(str(z),(45.65,96,z),6.4,'Fold',left)
label('СМ',(45.65,96,190),6.2,'Fold',left)
# Operator console. Button cap and coils are separately animated in UE.
pad('Night',(55,-31,4.7),(30,35,10.6),1.6)
pad('Tape',(55,-31,.35),(32,36,1.9),.46)
for x in (-1,1):
    for y in (-1,1):
        disc('Wire',(55+12*x,-31+14*y,10.4),1.5,1.2,identity,8)
pad('Teal',(52,-31,46),(24,31,86),2)
for i in range(8):pad('Wire',(39,-31,26+4*i),(2,24,1.5),.7)
pad('Night',(52,-31,91),(44,52,14),3)
pad('Wire',(52,-31,98),(43,51,2),1.1)
pad('Teal',(52,-31,99.2),(42,50,1.6),.68)
for k in (-1,1):
    for j in (-1,1):disc('Honey',(52+18*k,-31+22*j,100),1,2,identity,10)
disc('Tape',(41,-26,100.8),9,2,identity)
ring('Honey',(41,-26,101.8),7.9,.63)
for k in range(12):
    a=tau*k/12
    pad('Ivory',(41+9.8*cos(a),-26+9.8*sin(a),100.28),(1.42,.51,.21),0,R(a))
pad('Night',(61,-30,100.2),(14,40,1.1),1)
label('ПУСК',(42,-44,100.49),5.4,'Ivory',R(1.96))
label('ФАЗА  01',(64,-30,101),4,'Azure',R(-pi/2))
for i in range(16):pad('Azure' if i<12 else 'Wire',(58,-14-i*2.1,101.4),(4,1.4,1),.27)
for j in range(3):
    sweep(['Vermilion','Tape','Honey'][j],[(63,-28-j*4,23),(70,-28-j*4,22),
        (77,-28-j*4,14),(83,-28-j*4,4),(91,-28-j*4,2),(110,-33-j*4,2),
        (111,-61-j*4,2),(110,-70-j*4,12)],1.05)
g.save('Lab')
if '--lab-only' in sys.argv:parts.args.append('preview')
lathe('Vermilion',(0,0,0),[(.05,-3.1),(6.6,-3.1),(6.6,1.4),(6.1,2.6),(5.3,3),(.1,3.1)],identity,36)
ring('Beacon',(0,0,2.96),4.5,.24,n=32)
g.save('Start')
ring('Azure',(0,0,0),86,.48,ry,100)
for j in range(9):
    a=j*tau/9
    sweep('Azure',[(0,91*sin(a+i*.01),91*cos(a+i*.01)) for i in range(14)],.85,6)
g.save('Wave')

# Lost instrument tags in the apartment. Worn sight, reticle, patch cable,
# three porcelain insulators, dial and sprung copper jaws.
pad('Night',(0,0,13),(155,97,26),5)
pad('Wire',(0,0,26),(153,94,5),2)
pad('Teal',(0,0,30),(145,88,6),3)
for i in (-1,1):
    for j in (-1,1):disc('Honey',(i*64,j*36,34),3,4,identity,12)
    sweep('Honey',[(i*74,0,25),(i*82,0,24),(i*85,0,16),(i*82,0,7),(i*74,0,6)],2.1)
for i in range(3):
    x=-47+i*18
    y=19
    disc('Honey',(x,y,37),7,7,identity,16)
    for n in range(4):disc('Ivory',(x,y,43+n*5),6.7,3.8,identity,16)
    disc('Wire',(x,y,61),4,5,identity,16)
sweep('Vermilion',[(-47,19,62),(-49,18,73),(-42,15,76),(-22,15,71),(-14,15,66),(-11,19,62)],1.41)
for i,m in [(0,'Tape'),(1,'Honey'),(2,'Fold')]:
    disc(m,(32,1,34+i*3),30-3*i,4.1,identity,40)
for i in range(18):
    a=1.61+i*.24
    pad('Night',(32+21*cos(a),1+21*sin(a),42.58),(5 if i%4==0 else 3,.65,.9),.12,R(a),1)
sweep('Vermilion',[(32,1,43),(49,13,43)],1,8)
disc('Wire',(32,1,43),3,3,identity)
label('ПР-01',(-30,-15,34),11,'Fold',identity)
g.save('Relay')
objects['Relay'].location.x=-.19
objects['Start'].location=Vector((41,-26,102))/3600.
objects['Wave'].location=center/3600.
for image in bpy.data.images:
    if image.filepath and image.users:image.filepath='//../'+Path(image.filepath).parent.name+'/'+Path(image.filepath).name
bpy.ops.wm.save_as_mainfile(filepath=str(here/'Lab.blend'),compress=True)
print('TD_LAB_DONE')
