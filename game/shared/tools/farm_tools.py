"""Hand props, centred at the grip with the working end towards -Y."""
from geometry import box, faces, rings, write_obj


def bake_tools(out):
    for tool in ('Hoe', 'Axe', 'Pick', 'Can'):
        if tool == 'Can':
            rings(0,0,[(-.32,.16,.18),(-.09,.17,.19)],'sea')
            rings(0,0,[(-.1,.18,.2),(-.07,.18,.2)],'glint')
            for y in (-.13,.13):
                box(0,y,-.054,.036,.035,.14,'steel')
            box(0,0,0,.04,.29,.04,'cedar')
            box(0,-.29,-.17,.065,.35,.065,'sea',-.52)
            box(0,-.45,-.08,.12,.06,.1,'gold',-.52)
        else:
            box(0,-.26,0,.055,.98,.055,'cedar')
            box(0,-.68,0,.077,.09,.08,'brass')
            if tool == 'Hoe':
                box(0,-.76,-.084,.24,.042,.22,'steel',-.17)
                box(0,-.78,-.19,.24,.04,.042,'glint')
            elif tool == 'Axe':
                box(0,-.72,-.058,.08,.17,.2,'steel')
                box(0,-.72,-.16,.045,.22,.065,'glint')
            else:
                box(0,-.75,0,.08,.09,.31,'steel')
                for sign in (-1,1):
                    box(0,-.72,sign*.21,.044,.062,.16,'slate',-sign*.38)
        write_obj(out,'KitayamaHand'+tool,faces)
        faces.clear()
