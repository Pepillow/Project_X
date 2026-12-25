# Un servidor SSH mínimo, como el que llevan dentro las cámaras Sony: usuario y contraseña, y paso hacia un puerto de este ordenador.
# Solo para la autoprueba, que pone detrás una cámara simulada. Uso: python ssh.py 2222 usuario contraseña
import select, socket, sys, threading
import paramiko

puerto, usuario, clave = int(sys.argv[1]), sys.argv[2], sys.argv[3]
llave = paramiko.ECDSAKey.generate()
MAX = 32768


class Camara(paramiko.ServerInterface):
    def __init__(self):
        self.destinos = {}

    def get_allowed_auths(self, u):
        return "keyboard-interactive"

    def check_auth_interactive(self, u, sub):
        self.u = u
        return paramiko.InteractiveQuery("", "", ("Password: ", False))

    def check_auth_interactive_response(self, r):
        return paramiko.AUTH_SUCCESSFUL if self.u == usuario and list(r) == [clave] else paramiko.AUTH_FAILED

    def check_channel_direct_tcpip_request(self, n, origen, destino):
        if destino[0] != "localhost":  # como la FX3
            return paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED
        self.destinos[n] = destino
        return paramiko.OPEN_SUCCEEDED


def pasa(canal, destino):
    try:
        s = socket.create_connection(("127.0.0.1", destino[1]), 5)
        while True:
            r, _, _ = select.select([s, canal], [], [], 1)
            if s in r:
                d = s.recv(MAX)
                if not d:
                    break
                canal.sendall(d)
            if canal in r:
                d = canal.recv(MAX)
                if not d:
                    break
                s.sendall(d)
        s.close()
    except Exception as e:
        print("canal:", e, flush=True)
    canal.close()


def una(c):
    t = paramiko.Transport(c)
    t.get_security_options().ciphers = ("aes128-ctr",)  # el único que admiten
    t.add_server_key(llave)
    s = Camara()
    try:
        t.start_server(server=s)
    except Exception as e:
        print("ssh:", e, flush=True)
        return
    while t.is_active():
        k = t.accept(1)
        if k:
            threading.Thread(target=pasa, args=(k, s.destinos[k.get_id()]), daemon=True).start()


oye = socket.socket()
oye.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
oye.bind(("127.0.0.1", puerto))
oye.listen(8)
print("listo", flush=True)
while True:
    c, _ = oye.accept()
    threading.Thread(target=una, args=(c,), daemon=True).start()
