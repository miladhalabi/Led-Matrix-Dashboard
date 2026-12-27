#!/usr/bin/env python3
"""Tests the simulated clock against a small server that behaves as Big Matrix will (see BIG_MATRIX_PLAN.md).

Usage: check.py <simulator> [scenario ...]     The scenarios run at the same time, in about 20 seconds.
"""
import base64
import hashlib
import json
import os
import queue
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import traceback


class Connection:
    """One WebSocket connection, seen from the server."""

    def __init__(self, sock, rest):
        self.sock, self.rest, self.open = sock, rest, True
        self.texts, self.screens, self.pongs = queue.Queue(), [], queue.Queue()
        threading.Thread(target=self.read, daemon=True).start()

    def take(self, n):
        while len(self.rest) < n:
            part = self.sock.recv(65536)
            if not part:
                raise EOFError
            self.rest += part
        out, self.rest = self.rest[:n], self.rest[n:]
        return out

    def read(self):
        try:
            while True:
                first, second = self.take(2)
                length = second & 127
                if length == 126:
                    length = struct.unpack('>H', self.take(2))[0]
                assert first & 128 and second & 128 and length < 4097, 'the server would refuse this frame'
                mask = self.take(4)
                data = bytes(b ^ mask[i % 4] for i, b in enumerate(self.take(length)))
                kind = first & 15
                if kind == 1:
                    self.texts.put((time.time(), json.loads(data)))
                elif kind == 2:
                    self.screens.append((time.time(), data))
                elif kind == 10:
                    self.pongs.put(data)
        except (EOFError, OSError):
            self.open = False

    def frame(self, first, data):
        length = len(data)
        head = bytes([first, length]) if length < 126 else bytes([first, 126]) + struct.pack('>H', length)
        self.sock.sendall(head + data)

    def send(self, message):
        self.frame(0x81, message if isinstance(message, bytes) else json.dumps(message).encode())

    def wait(self, cmd, good=lambda m: True, seconds=8):
        """The next message of this kind for which good() is true."""
        end = time.time() + seconds
        while True:
            try:
                _, message = self.texts.get(timeout=max(0.01, end - time.time()))
            except queue.Empty:
                raise AssertionError(f'no "{cmd}" message as expected within {seconds} s') from None
            if message.get('cmd') == cmd and good(message):
                return message

    def forget(self):
        while not self.texts.empty():
            self.texts.get()

    def drop(self):
        self.sock.shutdown(socket.SHUT_RDWR)


class Server:
    def __init__(self):
        self.listener = socket.create_server(('127.0.0.1', 0))
        self.port = self.listener.getsockname()[1]
        self.registered, self.connections = [], queue.Queue()
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            sock, _ = self.listener.accept()
            data = b''
            while b'\r\n\r\n' not in data:
                data += sock.recv(65536)
            head, rest = data.split(b'\r\n\r\n', 1)
            lines = head.decode().split('\r\n')
            headers = {k.lower(): v for k, v in (line.split(': ', 1) for line in lines[1:])}
            if lines[0].startswith('POST /api/device/register '):
                while len(rest) < int(headers['content-length']):
                    rest += sock.recv(65536)
                assert json.loads(rest) == {'kind': 'clock'}
                me = {'id': f'clock-{len(self.registered) + 1}', 'secret': os.urandom(16).hex()}
                self.registered.append(me)
                body = json.dumps(me).encode()
                sock.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n' % len(body) + body)
                sock.close()
            elif lines[0].startswith('GET /ws/device '):
                key = hashlib.sha1((headers['sec-websocket-key'] + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest()
                sock.sendall(b'HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ' + base64.b64encode(key) + b'\r\n\r\n')
                self.connections.put(Connection(sock, rest))
            else:
                sock.close()

    def connection(self, seconds=8):
        """The next connection, after its first message."""
        c = self.connections.get(timeout=seconds)
        c.hello = c.texts.get(timeout=5)[1]
        return c


class Clock:
    def __init__(self, program, server, state, *options):
        self.output = []
        self.process = subprocess.Popen([program, '--server', f'http://127.0.0.1:{server.port}', '--state', state, *options],
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        for line in self.process.stdout:
            self.output.append(line.rstrip())

    def says(self, text, seconds=5):
        end = time.time() + seconds
        while time.time() < end:
            if any(text in line for line in self.output):
                return
            time.sleep(0.02)
        raise AssertionError(f'the clock did not say "{text}"')

    def stop(self):
        running = self.process.poll() is None
        self.process.terminate()
        self.process.wait()
        assert running, 'the clock stopped by itself'
        assert not any('ERROR' in line or 'runtime error' in line for line in self.output), 'a sanitizer found a problem'


def watch(connection, seconds):
    """What the matrix shows during the next seconds, as pictures of 32 columns."""
    start = len(connection.screens)
    end = time.time() + seconds
    while time.time() < end:
        connection.send({'type': 'look'})
        time.sleep(min(2, max(0.01, end - time.time())))
    pictures = connection.screens[start:]
    assert all(len(p) == 33 and p[0] == 3 for _, p in pictures)
    return [p[1:] for _, p in pictures]


def tape(pictures):
    """Joins pictures of a text that moves to the left into one long picture."""
    out, last = b'', None
    for p in pictures:
        moved = 32 if last is None else next((n for n in range(1, 6) if last[n:] == p[:-n]), 32)
        out += p[-moved:]
        last = p
    return out


HI = bytes([0x7f, 0x08, 0x08, 0x08, 0x7f, 0x00, 0x41, 0x7f, 0x41])  # "HI" in the font of the matrix


def pairing(start, server):
    clock = start()
    c = server.connection()
    assert c.hello == {**server.registered[0], 'version': 'simulated'}, c.hello
    time.sleep(1.5)
    assert c.texts.empty(), 'nothing may be sent before the welcome: the server is not listening yet'
    c.send({'type': 'message', 'text': 'too early'})
    c.send({'type': 'welcome', 'code': 'HIHIHI'})
    assert c.wait('settings')['message'] == '', 'a command before the welcome must be ignored'
    status = c.wait('status')
    assert status['prayers'] == ['05:10', '11:40', '14:20', '16:45', '18:05'] and status['version'] == 'simulated'
    clock.says('code HIHIHI')
    assert HI in tape(watch(c, 9)), 'the matrix does not show the code'
    c.send({'type': 'welcome'})  # somebody added it
    clock.says('server: connected')


def settings(start, server):
    clock = start()
    c = server.connection()
    c.send({'type': 'welcome'})
    before = c.wait('settings')
    wanted = {'alarm': '06:45', 'alarmOn': True, 'azanOn': True, 'volume': 11, 'music': 4, 'brightness': 7, 'clockSync': False,
              'nightOn': True, 'nightStart': '23:10', 'nightEnd': '05:20', 'nightBrightness': 2, 'method': 5}
    c.send({'type': 'set', 'settings': wanted})
    now = c.wait('settings')
    assert {k: now[k] for k in wanted} == wanted and now['city'] == before['city'], now
    clock.says('sound: volume 11')
    c.send({'type': 'set', 'settings': {'volume': 99, 'brightness': -3, 'nightBrightness': 50, 'method': 77}})
    now = c.wait('settings')
    assert (now['volume'], now['brightness'], now['nightBrightness'], now['method'], now['nightOn']) == (30, 1, 8, 5, True), now
    c.send({'type': 'set', 'settings': {'nightOn': False}})
    c.wait('settings')
    c.send({'type': 'set', 'settings': {'nightStart': '21:00'}})
    now = c.wait('settings')
    assert (now['nightStart'], now['nightEnd'], now['nightOn']) == ('21:00', '05:20', False), 'changing the hours must not turn night mode on'
    c.send({'type': 'set', 'n': 41, 'settings': {'city': 'Homs', 'volume': 3}})
    assert c.wait('settings')['volume'] == 3, 'the report comes before the answer'
    answer = c.wait('answer')
    assert answer['n'] == 41 and not answer['ok'] and 'reach' in answer['text'], answer  # it is offline
    c.send({'type': 'message', 'n': 42, 'text': 'مرحبا "HI" \\'})
    last = c.wait('settings')
    assert c.wait('answer') == {'cmd': 'answer', 'n': 42, 'ok': True, 'text': ''}
    c.send({'type': 'dance', 'n': 43})
    assert not c.wait('answer', lambda m: m['n'] == 43)['ok']
    clock.stop()

    start()  # the power was off
    c = server.connection()
    assert len(server.registered) == 1 and c.hello['id'] == 'clock-1', 'it must keep its identity'
    c.send({'type': 'welcome'})
    assert c.wait('settings') == last and last['message'] == 'مرحبا "HI" \\', 'it must keep its settings'


def messages(start, server):
    start()
    c = server.connection()
    c.send({'type': 'welcome'})
    c.wait('settings')
    for text, shown in (('HI', HI), ('anim,2,4,' + '3c42a5813c7eff7e', bytes([0x3c, 0x7e, 0xff, 0x7e]))):
        c.send({'type': 'message', 'n': 1, 'text': text})
        assert c.wait('answer')['ok']
        pictures = watch(c, 4)
        assert shown in tape(pictures) or any(shown in p for p in pictures), f'"{text}" is not shown at once'
    first, second = bytes(range(1, 33)), bytes([0xff, 0] * 16)  # an animation of the studio uses the whole matrix
    c.send({'type': 'message', 'n': 1, 'text': 'frames,2,10,' + base64.b64encode(first + second).decode()})
    assert c.wait('answer')['ok']
    pictures = watch(c, 3)
    assert min(pictures.count(first), pictures.count(second)) >= 8, 'the frames are not shown'
    c.send({'type': 'message', 'text': 'HI'})  # in the middle of the animation
    assert HI in tape(watch(c, 4))
    c.send({'type': 'message', 'n': 2, 'text': 'السلام عليكم'})
    assert c.wait('answer')['ok']
    pictures = watch(c, 3)
    assert sum(any(p) for p in pictures) > 20, 'the Arabic text does not move'
    c.send({'type': 'message', 'text': 'HI'})  # in the middle of the Arabic text
    assert HI in tape(watch(c, 4))
    c.forget()
    for text, why in (('a' * 512, 'long'), ('م' * 551, 'long'), ('anim,9,9,00', 'damaged'), ('anim,40,40,00', 'damaged'), ('frames,2,8,AAAA', 'damaged')):
        c.send({'type': 'message', 'n': 3, 'text': text})
        answer = c.wait('answer')
        assert not answer['ok'] and why in answer['text'], answer
    c.send({'type': 'message', 'n': 4, 'text': 'م' * 550})
    assert c.wait('answer')['ok']
    c.send({'type': 'do', 'action': 'prayer'})
    assert any(any(p) for p in watch(c, 2))


def alarm(start, server):
    clock = start('--time', '07:00:05')
    c = server.connection()
    c.send({'type': 'welcome'})
    status = c.wait('status')
    assert not status['ringing'] and status['time'] == '07:00', status
    c.send({'type': 'set', 'settings': {'alarm': '07:00', 'alarmOn': True, 'music': 3}})
    c.wait('status', lambda m: m['ringing'], 3)
    clock.says('sound: repeats track 3')
    c.send({'type': 'do', 'action': 'stop'})
    c.wait('status', lambda m: not m['ringing'], 3)
    clock.says('sound: stops')
    time.sleep(4)
    assert clock.output.count('sound: repeats track 3') == 1, 'a stopped alarm must stay off'
    c.send({'type': 'do', 'action': 'stop'})  # nothing rings: this must not stop the next sound
    time.sleep(0.5)
    c.forget()
    c.send({'type': 'do', 'action': 'ring'})
    c.wait('status', lambda m: m['ringing'], 3)
    time.sleep(1)
    assert clock.output.count('sound: stops') == 1
    c.send({'type': 'do', 'action': 'stop'})
    c.wait('status', lambda m: not m['ringing'], 3)


def azan(start, server):
    clock = start('--time', '14:19:55')
    c = server.connection()
    c.send({'type': 'welcome'})
    c.send({'type': 'set', 'settings': {'azanOn': True}})
    c.wait('settings', lambda m: m['azanOn'])
    c.drop()  # the azan does not need the server
    clock.says('sound: plays track 5', 9)
    c = server.connection()
    c.send({'type': 'welcome'})
    c.wait('status', lambda m: m['ringing'], 3)
    c.send({'type': 'do', 'action': 'stop'})
    c.wait('status', lambda m: not m['ringing'], 3)


def trouble(start, server):
    clock = start()
    c = server.connection()
    c.send({'type': 'welcome'})
    c.wait('status')
    for bad in (b'', b'{', b'[]', b'\xff\xfe', b'{"type":"set"}', b'{"type":"sync","now":1}', b'{"type":"message","text":"' + b'a' * 5000 + b'"}', b'[' * 3000):
        c.send(bad)
    c.frame(0x82, os.urandom(9000))  # pictures for a color panel
    c.frame(0x89, b'are you there')
    assert c.pongs.get(timeout=3) == b'are you there'
    c.frame(0x01, b'{"type":"set","sett')  # one message in three frames
    c.frame(0x00, b'ings":{"volume"')
    c.frame(0x80, b':9}}')
    assert c.wait('settings', lambda m: m['volume'] == 9)
    c.send({'type': 'update', 'version': '9.9.9', 'size': 5, 'sha256': 'a' * 64, 'signature': 'x'})
    assert c.wait('update')['failed'] == 'unsupported'

    time.sleep(1)
    assert not c.screens, 'pictures were sent although nobody watches'
    c.send({'type': 'look'})
    time.sleep(6.5)
    assert c.screens
    count = len(c.screens)
    time.sleep(2)
    assert len(c.screens) == count, 'pictures must stop when nobody watches any more'

    c.drop()
    c = server.connection()
    assert c.hello['id'] == 'clock-1'
    c.send({'type': 'refused'})  # the server lost this clock
    c.drop()
    c = server.connection()
    assert c.hello['id'] == 'clock-2' and len(server.registered) == 2, 'it must register again'
    clock.says('does not know this clock')


SCENARIOS = [pairing, settings, messages, alarm, azan, trouble]


def run(program, scenario, results):
    clocks = []
    with tempfile.TemporaryDirectory() as folder:
        server = Server()

        def start(*options):
            clocks.append(Clock(program, server, os.path.join(folder, 'state.txt'), *options))
            return clocks[-1]

        began = time.time()
        try:
            scenario(start, server)
            clocks[-1].stop()
            results[scenario.__name__] = f'PASS  {scenario.__name__} ({time.time() - began:.0f} s)'
        except Exception:
            for clock in clocks:
                clock.process.kill()
            time.sleep(0.2)
            output = '\n'.join('    ' + line for clock in clocks for line in clock.output[-25:])
            results[scenario.__name__] = f'FAIL  {scenario.__name__}\n{traceback.format_exc()}  The clock said:\n{output}'


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    chosen = [s for s in SCENARIOS if s.__name__ in sys.argv[2:] or len(sys.argv) == 2]
    results = {}
    threads = [threading.Thread(target=run, args=(os.path.abspath(sys.argv[1]), s, results)) for s in chosen]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    for scenario in chosen:
        print(results[scenario.__name__])
    sys.exit(any(r.startswith('FAIL') for r in results.values()) or not chosen)


main()
