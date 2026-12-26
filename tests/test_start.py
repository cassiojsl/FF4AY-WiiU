"""From the start of the port to the game: what it finds in its folder, and what it says when something is not right. Opens Cemu."""
import http.server
import os
import re
import shutil
import sys
import threading
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
from extract import DLC, GAME, own_wads, sort_wads

FOLDER = 'ff4tay-start-test'
PLAYS = 'game: filled in'
PUT = "The game's WAD was not found.\n\nCopy to the folder sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (USA version)\n- Downloadable content (DLC), USA version - optional\n\nPress HOME to exit.\n"
PUT_IN = {  # By the numbers the console has for its languages. Japanese and the rest are told in English.
    0: PUT, 1: PUT, 10: PUT,
    2: 'Le WAD du jeu est introuvable.\n\nCopiez dans le dossier sd:/wiiu/apps/ff4tay :\n- Final Fantasy IV: The After Years (version USA)\n- Contenu additionnel (DLC), version USA - facultatif\n\nAppuyez sur HOME pour quitter.\n',
    3: 'Das WAD des Spiels wurde nicht gefunden.\n\nKopieren Sie in den Ordner sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (USA-Version)\n- Zusatzinhalte (DLC), USA-Version - optional\n\nDrücken Sie HOME zum Beenden.\n',
    4: 'Il WAD del gioco non è stato trovato.\n\nCopiare nella cartella sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (versione USA)\n- Contenuto aggiuntivo (DLC), versione USA - facoltativo\n\nPremere HOME per uscire.\n',
    5: 'No se ha encontrado el WAD del juego.\n\nCopie en la carpeta sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (versión USA)\n- Contenido adicional (DLC), versión USA - opcional\n\nPulse HOME para salir.\n',
    9: 'O WAD do jogo não foi encontrado.\n\nCopie para a pasta sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (versão USA)\n- Conteúdo adicional (DLC), versão USA - opcional\n\nPressione HOME para sair.\n',
}

CHECKS = 'Checking the copy of the game. This is done only once.'
CHECKS_IN = {
    0: CHECKS, 1: CHECKS,
    2: "Vérification de la copie du jeu. Cette opération n'a lieu qu'une seule fois.",
    3: 'Die Kopie des Spiels wird überprüft. Dies geschieht nur einmal.',
    4: 'Verifica della copia del gioco. Viene eseguita una sola volta.',
    5: 'Comprobando la copia del juego. Esto se hace una sola vez.',
    9: 'Verificando a cópia do jogo. Isto é feito apenas uma vez.',
}


def as_code(*keys):
    """As the page has them."""
    return 'f(0x11, 0x22);\n' + ''.join('{{%s,\n  %s}}, HERE\n3};\n' % tuple(', '.join('0x%02x' % b for b in half) for half in (k[:9], k[9:])) for k in keys)


class StartTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        wads = sort_wads(own_wads(ROOT))
        cls.game, cls.dlc = wads[GAME].data, wads[DLC].data
        cls.game_start = wads[GAME].start
        with open(os.path.join(ROOT, 'keys', 'common-key.bin'), 'rb') as f:
            cls.key = f.read(16)
        with open(os.path.join(ROOT, 'keys', 'sd-key.bin'), 'rb') as f:
            cls.sd_key = f.read(16)
        cls.folder = os.path.join(build.SD, FOLDER)

    def tearDown(self):
        shutil.rmtree(self.folder, ignore_errors=True)

    def start(self, files, script='', until=PLAYS):
        shutil.rmtree(self.folder, ignore_errors=True)
        os.makedirs(self.folder)
        for name, data in files.items():
            with open(os.path.join(self.folder, name), 'wb') as f:
                f.write(data)
        return self.again(script, until)

    def again(self, script='', until=PLAYS):
        log = build.play(25, lambda log: until in log or 'log closed' in log or 'panic' in log, script='0 folder %s\n%s' % (FOLDER, script))
        self.no_key_in(log)
        return log

    def no_key_in(self, log):
        for key in (self.key, self.sd_key):
            for piece in (key[:4], key[4:8], key[-4:]):
                self.assertNotIn(piece.hex(), re.sub(r'0x|[ ,]', '', log.lower()))

    def test_plays(self):
        """The WADs by any name, checked once."""
        log = self.start({'a b.WAD': self.game, 'z.wad': self.dlc, 'common-key.bin': self.key})
        self.assertIn('screen: Checking', log)
        self.assertIn(PLAYS, log)
        log = self.again()
        self.assertNotIn('screen:', log)
        self.assertIn(PLAYS, log)

    def test_checks_in_each_language(self):
        for number, text in CHECKS_IN.items():
            log = self.start({'a.wad': self.game, 'common-key.bin': self.key}, '0 console %d\n' % number, 'screen: ')
            self.assertIn('screen: %s\n' % text.encode('latin-1').decode('utf-8', 'replace'), log)

    def test_key_of_bootmii(self):
        self.assertIn(PLAYS, self.start({'game.wad': self.game, 'keys.bin': bytes(0x114) + self.key + bytes(1024 - 0x124)}))

    def test_nothing_there(self):
        """Closing the program from a message ends it well."""
        log = self.start({}, '0 answer x\n')
        self.assertIn("the console's language: 1", log)  # As Cemu is set.
        self.assertIn('screen: ' + PUT, log)
        self.assertIn('log closed', log)
        self.assertNotIn(PLAYS, log)

    def test_nothing_there_in_each_language(self):
        for language, text in PUT_IN.items():
            self.assertIn('screen: ' + text.encode('latin-1').decode('utf-8', 'replace'), self.start({}, '0 console %d\n0 answer x\n' % language), language)

    def test_closed_at_a_message(self):
        # The screens are then the system's: to turn them off hangs the console, on its way back to the menu. Cemu does not mind, so the log tells.
        log = self.start({}, '0 answer x\n')
        self.assertIn('screen: left to the system', log)
        self.assertIn('log closed', log)

    def test_turned_off_for_the_game(self):
        log = self.start({'game.wad': self.game, 'common-key.bin': self.key}, until='enter g_main')
        self.assertIn('screen: turned off', log)
        self.assertNotIn('left to the system', log)

    def test_only_the_dlc(self):
        self.assertIn('screen: ' + PUT, self.start({'dlc.wad': self.dlc, 'common-key.bin': self.key}, '0 answer x\n'))

    def test_another_region(self):
        at = self.game.index(bytes.fromhex(GAME))
        other = bytearray(self.game)
        while at >= 0 and at < self.game_start:
            other[at + 7] = ord('P')
            at = other.find(bytes.fromhex(GAME), at)
        log = self.start({'game.wad': bytes(other), 'common-key.bin': self.key}, '0 answer x\n')
        self.assertIn('screen: This WAD is not the American version (WF4E) this port is made for.', log)

    def test_damaged(self):
        self.assertIn('screen: The WAD is damaged: game.wad. Copy it again.', self.start({'game.wad': self.game[:5000000], 'common-key.bin': self.key}, '0 answer x\n'))
        wrong = bytearray(self.game)
        wrong[-3000000] ^= 1
        self.assertIn('screen: The WAD is damaged: game.wad. Copy it again.', self.start({'game.wad': bytes(wrong), 'common-key.bin': self.key}, '0 answer x\n'))
        log = self.start({'a.wad': bytes(wrong), 'b.wad': self.game, 'common-key.bin': self.key})  # There is a good one too.
        self.assertIn(PLAYS, log)

    def test_damaged_dlc(self):
        log = self.start({'game.wad': self.game, 'dlc.wad': self.dlc[:3000000] + bytes(len(self.dlc) - 3000000), 'common-key.bin': self.key}, '0 answer a\n')
        self.assertIn('screen: The WAD of the DLC is damaged: dlc.wad.', log)
        self.assertIn(PLAYS, log)

    def of_europe(self, wad, title):
        at, other = wad.index(bytes.fromhex(title)), bytearray(wad)
        while 0 <= at < 0x4000:
            other[at + 7] = ord('P')
            at = other.find(bytes.fromhex(title), at + 1)
        return bytes(other)

    def test_dlc_of_another_region(self):
        log = self.start({'game.wad': self.game, 'dlc.wad': self.of_europe(self.dlc, DLC), 'common-key.bin': self.key}, '0 answer a\n')
        self.assertIn('screen: The WAD of the DLC is not the American version', log)
        self.assertIn(PLAYS, log)

    def test_names_the_right_one(self):
        """A cut copy beside a good one is nobody's trouble, and a DLC alone is not a damaged game."""
        log = self.start({'game.wad': self.game, 'old.wad': self.game[:5000000], 'common-key.bin': self.key})
        self.assertIn(PLAYS, log)
        self.assertNotIn('is damaged', log.replace('content', ''))
        log = self.start({'dlc.wad': self.dlc[:3000000], 'common-key.bin': self.key}, '0 answer x\n')
        self.assertIn('screen: ' + PUT, log)

    def test_key_from_the_page(self):
        """Asked for, fetched and kept. A wrong answer is told, and can be tried again."""
        pages = [as_code(bytes(range(16))), as_code(self.sd_key, self.key)]

        class Handler(http.server.BaseHTTPRequestHandler):
            seen = []

            def do_GET(self):
                self.seen.append((self.path, dict(self.headers)))
                body = pages[min(len(self.seen), len(pages)) - 1].encode()
                self.send_response(200)
                self.send_header('Content-Length', str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *_):
                pass
        server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            log = self.start({'game.wad': self.game, 'common-key.bin': bytes(16)}, '0 page http://127.0.0.1:%d/page\n0 answer aa\n' % server.server_port)
        finally:
            server.shutdown()
        self.assertIn('screen: The Wii common key is missing.', log)
        self.assertIn('screen: Could not get the key.', log)
        self.assertIn(PLAYS, log)
        self.assertEqual([path for path, _ in Handler.seen], ['/page', '/page'])
        with open(os.path.join(self.folder, 'common-key.bin.bad'), 'rb') as f:
            self.assertEqual(f.read(), bytes(16))  # What the player had there is still theirs.
        with open(os.path.join(self.folder, 'common-key.bin'), 'rb') as f:
            self.assertEqual(f.read(), self.key)

    def test_finds_keys_in_code(self):
        path, text = build.build_test('key_test', ['tests/key_test.c', 'src/log.c', 'src/load/key.c', 'src/load/fetch.c', 'src/script.c'] + STAND_INS), os.path.join(build.SD, 'ff4tay-key-test.txt')
        try:
            with open(text, 'w', newline='\n') as f:
                f.write(as_code(self.key, self.sd_key))
            log = build.play(20, lambda log: 'key: done' in log, path)
        finally:
            os.remove(text)
        self.assertIn('key: done', log)
        self.assertNotIn('bad:', log)
        self.no_key_in(log)


STAND_INS = ['tests/key_test_rest.c']

if __name__ == '__main__':
    unittest.main()
