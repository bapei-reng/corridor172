def build(box):
    """Retrofit the ten lab fixtures and the rotation exit fixture, in cm."""
    for i, x in enumerate([100 + 400*j for j in range(10)] + [4160]):
        failed = i in (2, 6)
        for s, end in ((-1, 'A'), (1, 'B')):
            prefix = 'Lamp_%02d_%s_' % (i, end)
            # Folded side rails and cross seals stay outside the 86 x 160 lens.
            box(prefix+'Rail', (x+s*44.6, 0, 296.85), (2.6, 166, 1.6), 'steel')
            box(prefix+'Seal', (x, s*81.6, 297), (86, 2.6, 1.4), 'dark')
            box(prefix+'Ballast', (x, s*87, 297.8), (88, 8, 4.4), 'dark')
            box(prefix+'Cover', (x-10, s*87, 295.55), (52, 6.6, .5), 'ivory')
            for j in range(3):
                box(prefix+'Vent%d'%j, (x+5*j, s*87, 295.22), (2.4, 4.6, .2), 'dark')
            box(prefix+'Status', (x+28, s*87, 295.4), (12, 2, .5),
                'amber' if failed else 'teal')
            for j, k in enumerate((-1, 1)):
                worn = failed or (i+j+s) % 4 == 0
                box(prefix+'Latch%d'%j, (x+k*41, s*86, 295.55), (4, 10, .7),
                    'rust' if worn else 'steel')
            box(prefix+'Chip', (x-33+(i*13+s*3)%31, s*89.9, 295.26),
                (8 if failed else 2+i%4, .8, .12), 'rust')
