def build(box):
    """Recessed service channels and two-piece lock housings on the fixed jambs."""
    for face, direction in [('Entry', -1), ('Exit', 1)]:
        for side, sign in [('L', -1), ('R', 1)]:
            def plate(name, depth, y, z, thickness, width, height, mat):
                # Depth measured outwards from the divider face, in cm.
                box('Lock_' + face + side + '_' + name,
                    (1900 + direction * (9 + depth + thickness / 2), sign * y, z),
                    (thickness, width, height), mat)

            plate('Bed', 0, 75, 124, 1.2, 14, 230, 'dark')
            plate('Spine', 1.2, 69.5, 124, 1.1, 2, 229, 'steel')
            plate('Line', 1.2, 79, 124, 1, 1.4, 227, 'rust')
            plate('Return', 1.2, 76, 124, .8, 1, 227, 'steel')
            for i, z in enumerate((24, 87, 176, 227)):
                plate('Clamp%d' % i, 2.3, 75, z, .8, 13.5, 4, 'steel')
                plate('Pin%d' % i, 3.1, 79, z, .45, 1.6, 1.6, 'dark')

            plate('Boot', 2.3, 75, 14, 1.3, 14, 10, 'rust')
            plate('Socket', 2.3, 75, 133, 1.4, 14, 49, 'steel')
            plate('Case', 3.7, 75, 138, 1.1, 13, 37, 'ivory')
            plate('Bezel', 4.8, 75, 148, .5, 10, 8, 'dark')
            plate('Lens', 5.3, 75, 149, .25, 7, 1.6, 'amber')
            for i in range(5):
                plate('Vent%d' % i, 3.7, 75, 110 + i * 1.8, .6, 10, .95, 'dark')
            for i, (y, z) in enumerate(((70, 154), (80, 122))):
                plate('Bolt%d' % i, 4.8, y, z, .35, 1.2, 1.2, 'steel')
            # Irregular chips on the exposed lower lip.
            for i, length in enumerate((3.6, 1.4, .8)):
                plate('Chip%d' % i, 4.8, 71 + i * 2.8, 120 + .44 * i,
                      .12, length, .55, 'rust' if i != 1 else 'steel')
