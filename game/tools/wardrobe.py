"""Garments on the shared character rig, facing -Y with Z up."""
import geometry
from geometry import box, face, puff, rings


def backpack():
    box(0,.166,1.183,.332,.159,.404,'bag')
    box(0,.246,1.257,.342,.044,.186,'wood')
    box(0,.252,1.074,.267,.05,.117,'cedar')
    box(0,.272,1.175,.34,.012,.023,'beam')
    box(0,.282,1.161,.045,.015,.056,'brass')
    box(.078,.273,1.304,.094,.014,.044,'chalk')
    box(.078,.281,1.304,.068,.006,.01,'blue')
    for s in (-1,1):
        box(s*.144,-.099,1.247,.048,.045,.294,'bag')
        box(s*.144,0,1.381,.048,.29,.043,'bag')
        box(s*.115,.27,1.246,.029,.015,.184,'bag')
        box(s*.115,.279,1.207,.035,.015,.025,'brass')
        box(s*.115,.279,1.206,.023,.02,.012,'wood')
    box(-.164,.256,1.063,.009,.009,.165,'brass')
    for j, color in enumerate(('red','ivory','red','gold')):
        box(-.164,.256,.951+j*.018,.048,.03,.018,color)


def top(look):
    style, coat, trim = look['outfit'], look['coat'], look['accent']
    width = {'sailor':.228, 'hoodie':.22, 'jacket':.215, 'uniform':.195}.get(style,.205)
    fitted = look['gender']=='female'
    if fitted:
        # Sloping shoulder, higher waist and room for layered outerwear.
        ease = .018 if style in ('hoodie','jacket','sailor') else 0
        rings(0,0,[(.901,width+.006,.143),(.975,.181+ease,.134),(1.065,.164+ease,.124),
                   (1.19,.19+ease,.147),(1.275,width,.151),(1.336,width-.005,.13),
                   (1.379,.145,.109),(1.426,.081,.078)],coat,12)
    else:
        rings(0,0,[(.901,width,.14),(1.03,width-.019,.133),(1.32,width,.147),
                   (1.39,.17,.115),(1.426,.086,.082)],coat)
    rings(0,0,[(1.39,.072,.07),(1.51,.076,.079)],look['skinTone'])
    rings(0,0,[(1.374,.112,.11),(1.436,.086,.086)],trim if style in ('hoodie','tee') else 'whiteCloth')
    if style == 'uniform':
        rings(0,0,[(.907,.199,.143),(.948,.194,.144)],'ink')
        box(0,-.145,1.251,.045,.028,.241,trim)
        box(0,-.14,1.371,.06,.035,.046,trim)
        box(.095,-.119,1.207,.087,.028,.087,coat)
        box(.095,-.136,1.236,.084,.009,.014,trim)
    elif style == 'smock':
        if fitted:
            rings(0,0,[(.754,.253,.174),(.885,.225,.163),(1.046,.175,.132)],coat,12)
            rings(0,0,[(1.019,.189,.143),(1.062,.17,.133)],trim,12)
            for s in (-1,1):
                box(s*.041,.148,1.034,.078,.042,.062,trim)
                box(s*.032,.175,.955,.033,.023,.132,trim,.18)
        else:
            rings(0,0,[(.765,.231,.171),(1.02,.19,.151)],coat)
        for z in (.87,1,1.13,1.26):
            box(.017,-.15,z,.023,.016,.023,'cream')
        for s in (-1,1):
            box(s*.115,-.135,.905,.102,.034,.11,coat)
            box(s*.115,-.154,.948,.102,.01,.012,trim)
    elif style == 'sailor':
        widths = (.233,.189,.216,.23) if fitted else (.233,)*4
        for z,w in zip((.94,1.065,1.19,1.315),widths):
            rings(0,0,[(z,w,.156),(z+.036,w,.156)],trim,12 if fitted else 8)
    elif style == 'track':
        box(0,-.145,1.14,.02,.019,.51,trim)
        for s in (-1,1):
            box(s*.113,-.122,1.277,.129,.033,.045,trim)
        box(0,.145,1.212,.245,.028,.16,'whiteCloth')
        for x in (-.055,.055):
            box(x,.166,1.212,.024,.015,.12,coat)
            box(x-.02,.166,1.26,.05,.015,.022,coat)
    elif style == 'hoodie':
        puff(0,.117,1.341,.181,.105,.136,coat)
        rings(0,0,[(1.34,.149,.15),(1.41,.134,.126)],coat)
        box(0,-.135,1.035,.254,.046,.125,coat)
        box(0,-.16,1.087,.181,.01,.014,trim)
        for s in (-1,1):
            box(s*.049,-.154,1.287,.009,.012,.179,'ivory')
            box(s*.049,-.154,1.199,.012,.014,.027,trim)
    elif style == 'cardigan':
        box(0,-.14,1.285,.09,.02,.184,'ivory')
        for s in (-1,1):
            for i in range(6):
                box(s*(.012+i*.014),-.148,1.199+i*.035,.035,.02,.041,trim)
        box(0,-.138,1.056,.036,.024,.287,trim)
        for i in range(4):
            box(0,-.158,.96+i*.066,.017,.008,.017,'brass')
        rings(0,0,[(.90,.209,.144),(.944,.205,.144)],trim)
    elif style == 'jacket':
        rings(0,0,[(1.343,.139,.139),(1.425,.128,.123)],coat)
        box(0,-.146,1.148,.014,.023,.473,'steel')
        for s in (-1,1):
            box(.103*s,-.125,1.226,.117,.031,.091,coat)
            box(.103*s,-.149,1.26,.117,.017,.032,trim)
            box(.103*s,-.163,1.25,.013,.01,.013,'brass')
        rings(0,0,[(.896,.219,.145),(.958,.217,.145)],'ink')
    elif style == 'tee':
        box(0,-.14,1.213,.188,.019,.13,trim)
        for i in range(3):
            box(-.053+i*.053,-.154,1.199+i*.011,.032,.009,.043+i*.022,coat)


def dress(look, joints):
    trim, extras = look['accent'], look['extras']
    geometry.joint = joints['hips']
    rings(0,0,[(.8,.174,.12),(.96,.165,.12)],look['pants'])
    if look['bottom'] == 'skirt':
        rings(0,0,[(.8,.212,.15),(.945,.177,.13)],look['pants'],12)
    geometry.joint = joints['chest']
    top(look)
    if 'belt' in extras:
        rings(0,0,[(.916,.235,.162),(.962,.23,.159)],'bag')
        box(0,-.158,.939,.078,.02,.045,'brass')
        box(0,-.171,.939,.052,.01,.024,'wood')
    if 'scarf' in extras:
        rings(0,0,[(1.363,.157,.15),(1.411,.162,.154),(1.45,.105,.109)],trim)
        box(-.064,-.166,1.27,.072,.029,.23,trim)
        box(-.064,-.184,1.179,.072,.01,.017,'whiteCloth')
        box(-.066,.143,1.269,.083,.025,.239,trim)
    if 'record' in extras:
        box(.109,-.142,1.245,.085,.025,.086,'ink')
        box(.109,-.158,1.245,.039,.011,.041,'ivory')
        box(.109,-.167,1.245,.012,.009,.013,look['coat'])
    if 'satchel' in extras:
        backpack()
    if 'crossbody' in extras:
        for i in range(15):
            x = -.14 + i*.021
            box(x,-.163+.035*(x/.16)**2,1.378-i*.028,.046,.021,.042,'bag')
        box(.152,-.138,.925,.185,.117,.162,'wood')
        box(.152,-.202,.963,.192,.021,.091,'bag')
        box(.152,-.218,.921,.033,.013,.037,'brass')


def arm(look, joints, s, side):
    x = s*.214
    coat, trim, skin = look['coat'], look['accent'], look['skinTone']
    long_sleeve = look['outfit'] in ('hoodie','cardigan','jacket','track')
    cuff = 1.029 if long_sleeve else (1.195 if look['outfit'] == 'tee' else 1.137)
    geometry.joint = joints[side+'Arm']
    if not long_sleeve:
        rings(x,0,[(1.035,.048,.047),(1.24,.063,.06)],skin)
    fitted = look['gender']=='female'
    sleeve = .059 if fitted else .075
    shoulder = .069 if fitted else .083
    rings(x,0,[(cuff,sleeve,sleeve),(1.264,shoulder-.003,shoulder),
               (1.315,shoulder,shoulder),(1.35 if fitted else 1.368,.043,.053)],coat)
    if not long_sleeve:
        rings(x,0,[(cuff,sleeve+.002,sleeve+.002),(cuff+.024,sleeve+.004,sleeve+.004)],trim)
    geometry.joint = joints[side+'Elbow']
    elbow = .045 if fitted else .052
    rings(x,0,[(.817,.032,.033),(1.004,elbow,elbow),(1.078,.046,.047)],skin)
    if long_sleeve:
        wrist = .045 if fitted else .051
        rings(x,0,[(.878,wrist,wrist),(1.034,sleeve,sleeve),(1.091,sleeve-.006,sleeve-.006)],coat)
        rings(x,0,[(.87,wrist+.001,wrist+.001),(.913,wrist+.009,wrist+.009)],trim)
    puff(x,-.009,.786,.039 if fitted else .043,.045,.074 if fitted else .078,skin)
    box(x-s*.032,-.038,.802,.025,.037,.054,skin)
    if s > 0 and 'watch' in look['extras']:
        rings(x,0,[(.837,.044,.045),(.868,.05,.051)],'ink')
        box(x+.046,0,.855,.018,.052,.048,'steel')


def leg(look, joints, s, side):
    x = s*.092
    style, color, trim = look['bottom'], look['pants'], look['accent']
    if style == 'auto':
        style = 'joggers' if look['outfit'] == 'track' else 'trousers'
    short = style in ('shorts', 'skirt')
    geometry.joint = joints[side+'Thigh']
    tapered = look['gender']=='female' and style!='cargo'
    knee = .062 if tapered else .075
    if short:
        rings(x,0,[(.47,.061,.065),(.81,.081,.094)],look['skinTone'])
        rings(x,0,[(.603,.089,.097),(.895,.098,.114)],'ink' if style == 'skirt' else color)
        if style == 'skirt':
            # Keep a lined core behind the pleats when the legs move apart.
            rings(x,0,[(.596,.131,.129),(.864,.108,.127)],color,10)
            for front in (-1,1):
                def fold(u,v,z):
                    flare = (.866-z)/.29
                    return (s*u*(.197+.072*flare),front*v*(.133+.046*flare),z)
                profile = [(0,1),(.17,.94),(.23,1),(.45,.92),(.51,.96),(.73,.78),
                           (.78,.83),(.96,.49),(1,0)]
                if s*front > 0:
                    profile.reverse()
                for (u,v),(a,b) in zip(profile,profile[1:]):
                    for lo,hi,c in ((.576,.601,trim),(.601,.866,color)):
                        face(c,fold(u,v,lo),fold(a,b,lo),fold(a,b,hi),fold(u,v,hi))
        else:
            rings(x,0,[(.595,.091,.101),(.626,.092,.101)],trim)
    else:
        rings(x,0,[(.475,knee,knee+.004),(.62,knee+.009,.094),(.83,.099,.12),(.895,.096,.114)],color)
        if style == 'cargo':
            box(x+s*.079,0,.67,.046,.15,.126,color)
            box(x+s*.091,0,.716,.049,.161,.042,trim)
            box(x+s*.118,0,.71,.008,.018,.018,'brass')
    geometry.joint = joints[side+'Knee']
    if short:
        rings(x,0,[(.119,.043,.049),(.35,.063,.07),(.451,.057,.061),(.526,.061,.066)],look['skinTone'])
        rings(x,0,[(.112,.051,.057),(.274,.061,.069)],'ivory')
        rings(x,0,[(.247,.062,.071),(.264,.063,.072)],trim)
    else:
        ankle = .055 if tapered else .067
        rings(x,0,[(.119,ankle,ankle+.005),(.347,knee+.007,knee+.014),(.53,knee+.002,knee+.006)],color)
        if style == 'joggers':
            box(x+s*(knee-.004),0,.314,.012,.034,.357,trim)
            rings(x,0,[(.117,.07,.075),(.16,.071,.077)],trim)


def shoe(look, joints, s, side):
    geometry.joint = joints[side+'Shoe']
    x = s*.092
    style, color, trim = look['shoes'], look['shoeColor'], look['accent']
    formal = style in ('boots','loafers')
    rings(x,-.042,[(.014,.077,.136),(.05,.078,.137),(.099,.068,.116),(.147,.057,.067)],color)
    rings(x,-.042,[(.009,.078,.137),(.035,.078,.137)],'beam' if formal else 'chalk')
    if style in ('boots','highTops'):
        height = .264 if style == 'boots' else .19
        rings(x,0,[(.072,.081,.098),(height,.083,.092)],color)
        rings(x,0,[(height-.026,.084,.093),(height,.085,.095)],'bag' if formal else trim)
        if formal:
            box(x+s*.08,0,height-.015,.012,.043,.025,'brass')
    if style == 'loafers':
        box(x,-.105,.112,.116,.037,.014,'bag')
        box(x,-.105,.122,.05,.015,.009,'brass')
    elif not formal:
        box(x,.075,.075,.062,.014,.029,trim)
        for j in range(3):
            box(x,-.126+j*.022,.106+j*.009,.08,.009,.01,'ivory')


def limbs(look, joints):
    for s, side in [(-1,'R'), (1,'L')]:
        arm(look, joints, s, side)
        leg(look, joints, s, side)
        shoe(look, joints, s, side)
