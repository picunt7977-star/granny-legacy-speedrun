import unittest, tempfile, configparser, io, contextlib
from pathlib import Path
import pace

class TestPace(unittest.TestCase):
    def test_routing(self):
        rows=['0:10.000 Door 1.0 Easy seed 1 | 0:04.000 Key, 0:07.000 Key',
              '0:11.000 Door 1.0 Easy seed 1 | 0:03.000 Key, 0:09.000 Key']
        for target in ['Car 1.0 Easy seed 1','Door 1.0 Easy seed 2','Door 1.0+Extras Easy seed 1',
                       'Door 1.0 Easy seed 1 mods: Glitches','Door 1.0 Hard seed 1']:
            rows.append('0:12.000 '+target+' | 0:01.000 Key, 0:02.000 Key')
        rows.extend(['0:12.000 Door 1.0 Easy seed 1 | 0:01.000 Hammer, 0:02.000 Key',
                     '0:08.000 Door 1.0 Easy seed 1 | 0:06.000 Key, 0:02.000 Key'])
        with tempfile.TemporaryDirectory() as td:
            game=Path(td)
            (game/'runs.txt').write_text('\n'.join(rows))
            pace.refresh(game)
            cfg=configparser.ConfigParser()
            cfg.read(game/'pace-v4.ini')
            for exit in ('Auto','Door'):
                section=cfg['v1.0_Easy_1_'+exit]
                self.assertEqual([section.getint(k) for k in ('finish','g0','g1','g2')],[10000,3000,3000,2000])
            with contextlib.redirect_stdout(io.StringIO()) as out:pace.report(game)
            self.assertIn('8.000 с',out.getvalue())
            self.assertIn('Старт → Key',out.getvalue())
