"""Field tools in grip space. The other palm sits along -Y, cutting edges face -Z."""
from math import cos, pi, sin
from geometry import cross, face, faces, rings, sub, unit, write_obj


def tube(a,b,r,s,color,n=10):
    axis = unit(sub(b,a))
    u = unit(cross(axis,(1,0,0)))
    v = cross(axis,u)
    rows = []
    for p,radius in ((a,r),(b,s)):
        rows.append([tuple(x+radius*(y*cos(i*2*pi/n)+z*sin(i*2*pi/n)) for x,y,z in zip(p,u,v))
                     for i in range(n)])
    lo,hi = rows
    face(color,*reversed(lo))
    face(color,*hi)
    for i in range(n):
        face(color,lo[i-1],lo[i],hi[i],hi[i-1])


def blade(sections):
    # Cross sections from poll to edge: height, centre, half width, half depth, finish.
    last = None
    for z,y,w,d,color in sections:
        row = [(i*w,y+j*d,z) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
        if last:
            for i in range(4):
                face(color,last[i-1],row[i-1],row[i],last[i])
        else:
            face(color,*row)
        last = row
    face(color,*reversed(row))


def implement(tool):
    end = {'Hoe':.885,'Axe':.81,'Pick':.86}[tool]
    def shaft(a,b,r,s,color):
        tube((0,-a,0),(0,-b,0),r,s,color)
    shaft(-.145,-.11,.021,.029,'wood')
    shaft(-.11,.07,.029,.023,'beam')
    shaft(.07,end,.023,.031,'cedar')
    for a in (-.105,.056):
        shaft(a,a+.014,.03,.03,'brass')
    shaft(end-.145,end-.08,.032,.034,'wood')
    shaft(end-.085,end-.055,.036,.036,'brass')
    shaft(end-.055,end+.055,.049,.046,'steel')
    shaft(end+.055,end+.067,.029,.025,'wood')
    y = -end
    if tool=='Hoe':
        blade([(.04,y,.035,.04,'slate'),(-.062,y,.035,.038,'steel'),
               (-.107,y+.014,.114,.013,'slate'),(-.185,y+.037,.124,.009,'steel'),
               (-.22,y+.054,.12,.003,'glint')])
    elif tool=='Axe':
        blade([(.075,y,.037,.052,'slate'),(.018,y,.042,.058,'steel'),
               (-.074,y,.035,.06,'steel'),(-.154,y+.015,.019,.105,'slate'),
               (-.182,y+.023,.012,.119,'steel'),(-.213,y+.025,.003,.122,'glint')])
    else:
        blade([(.292,y+.083,.048,.004,'glint'),(.253,y+.059,.045,.013,'glint'),
               (.128,y+.017,.025,.031,'slate'),(.054,y,.037,.05,'steel'),
               (-.055,y,.037,.05,'steel'),(-.17,y+.024,.023,.026,'steel'),
               (-.266,y+.067,.011,.012,'slate'),(-.307,y+.093,.002,.003,'glint')])


def watering_can():
    rings(0,-.10,[(-.37,.149,.175),(-.34,.16,.19),(-.15,.157,.184),(-.125,.132,.155)],'sea',16)
    for z in (-.356,-.19):
        rings(0,-.10,[(z,.164,.193),(z+.012,.164,.193)],'glass',16)
    rings(0,-.10,[(-.128,.135,.158),(-.113,.135,.158)],'glint',16)
    rings(0,-.10,[(-.114,.118,.14),(-.11,.118,.14)],'steel',16)
    for s in (-1,1):
        tube((0,-.10+s*.171,-.17),(0,-.10+s*.169,-.04),.017,.016,'glass')
        tube((0,-.10+s*.169,-.04),(0,-.10+s*.127,0),.016,.017,'brass')
    tube((0,.037,0),(0,-.237,0),.023,.023,'cedar')
    tube((0,-.22,-.307),(0,-.53,-.136),.047,.023,'glass')
    tube((0,-.29,-.19),(0,-.42,-.20),.009,.009,'sea')
    tube((0,-.51,-.147),(0,-.584,-.106),.023,.071,'brass',12)
    tube((0,-.584,-.106),(0,-.595,-.10),.071,.068,'steel',12)
    for i in range(8):
        a = i*pi/4
        x,y,z = .042*cos(a),-.595+.020*sin(a),-.10+.037*sin(a)
        tube((x,y+.004,z-.002),(x,y-.004,z+.002),.006,.006,'glint',6)


def bake_tools(out):
    for tool in ('Hoe','Axe','Pick','Can'):
        if tool=='Can':
            watering_can()
        else:
            implement(tool)
        write_obj(out,'KitayamaHand'+tool,faces)
        faces.clear()
