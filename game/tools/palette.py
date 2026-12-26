"""Ordered swatches: the order is part of the mesh UV layout."""
colors = dict(road='89929e',stone='d2c5a5',chalk='fff4d8',cream='ffd299',mint='97ddbf',
    wood='965437',cedar='c78048',beam='60383a',tile='385780',slate='6186a3',clay='cf6035',
    glass='388fa3',glint='9ce3dc',ink='252c43',red='f33e30',gold='ffbd31',blue='1674b6',
    leaf='6cb942',lime='bcdf3e',pine='21845a',grass='99cd45',dark='35476a',skin='ffbd8d',
    hair='39283c',bag='984c29',sea='21c4c8',hill='55aca0',far='87c3ce',cloud='fff6e0',
    pink='ff8493',sky='68d2ff',white='fffaf0')

# Keep a separate UV island when the same pigment covers different substrates.
VARIANTS = dict(brass='gold', steel='dark', lacquer='ink', ivory='white',
                auburn='cedar', greyHair='slate', redCloth='red', blueCloth='blue',
                greenCloth='pine', whiteCloth='white', brownCloth='wood', blackCloth='ink')
