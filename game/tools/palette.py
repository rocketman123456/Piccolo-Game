"""Ordered swatches: the order is part of the mesh UV layout."""
colors = dict(road='86878a',stone='bcb6a5',chalk='fff5d9',cream='f2d8ab',mint='abd1b8',
    wood='81523a',cedar='ab7451',beam='553934',tile='455672',slate='647990',clay='af5639',
    glass='568292',glint='aad2ce',ink='262b3a',red='dc4031',gold='ffc354',blue='276397',
    leaf='629541',lime='a8c74c',pine='30684b',grass='9bab56',dark='344157',skin='ffbb89',
    hair='322535',bag='784731',sea='46b7c6',hill='669c91',far='90b9bb',cloud='fff6e0',
    pink='ed8176',sky='88cef2',white='f9f8ee')

# Keep a separate UV island when the same pigment covers different substrates.
VARIANTS = dict(brass='gold', steel='dark', lacquer='ink', ivory='white',
                auburn='cedar', greyHair='slate', redCloth='red', blueCloth='blue',
                greenCloth='pine', whiteCloth='white', brownCloth='wood', blackCloth='ink')
