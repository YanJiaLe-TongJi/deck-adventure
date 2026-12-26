"""Optional LAN discovery. The address comes from recvfrom, never the reply body."""
from dataclasses import dataclass
import ipaddress
import re
import secrets
import socket
import threading
import time

import psutil

from coop.server.room import CODE_ALPHABET
from coop.lan.net import VERSION, local_ip

PORT, FIND_PORT = 28765, 28766
_PREFIX = f"DeckAdventure-LAN/{VERSION} ".encode("ascii")


@dataclass(frozen=True)
class Adapter:
    name: str
    address: str
    netmask: str

    @property
    def network(self):
        return ipaddress.IPv4Network((self.address, self.netmask), strict=False)

    @property
    def label(self):
        return f"{self.address}    ·    {self.name}"

    @property
    def loopback(self):
        return self.address.startswith("127.")


def adapters():
    available = []
    stats = psutil.net_if_stats()
    for name, addresses in psutil.net_if_addrs().items():
        if name not in stats or not stats[name].isup:
            continue
        for item in addresses:
            if item.family != socket.AF_INET or not local_ip(item.address) or item.address.startswith("127."):
                continue
            a = Adapter(name, item.address, item.netmask or "255.255.255.0")
            try:
                a.network
            except ValueError:
                continue
            available.append(a)
    def rank(a):
        return (a.address.startswith("169.254."), bool(re.search(
            r'virtual|vpn|tun|tap|hyper-v|wsl|zerotier|tailscale|vmware|vbox|clash', a.name, re.I)),
                not re.search(r'WLAN|Wi-?Fi|Ethernet|以太网|无线', a.name, re.I))
    available.sort(key=rank)
    available.append(Adapter("仅本机测试", "127.0.0.1", "255.0.0.0"))
    return available


def port_number(s):
    if not re.fullmatch("[0-9]{1,5}", str(s)) or not 1 <= int(s) <= 65535:
        raise ValueError("端口应为 1 至 65535 的整数")
    return int(s)


def invitation(text, code):
    parts = text.strip().replace("：", ":").upper().partition("#")
    address, sep, port = parts[0].strip().partition(":")
    if not local_ip(address):
        raise ValueError("请填写房主的局域网 IPv4 地址，或粘贴完整邀请")
    code = (parts[2] if parts[1] else code).strip().upper()
    if len(code) != 6 or any(c not in CODE_ALPHABET for c in code):
        raise ValueError("请输入房主显示的六位房间码")
    return address, port_number(port if sep else PORT), code


class Responder:
    """Single responder per network. Refusing UDP does not disable direct TCP."""
    def __init__(self, adapter, tcp_port, udp_port=FIND_PORT):
        self.adapter = adapter
        self.tcp_port = tcp_port
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            self.sock.bind((adapter.address if adapter.loopback else "", udp_port))
            self.udp_port = self.sock.getsockname()[1]
            self.sock.settimeout(.35)
        except OSError:
            self.sock.close()
            raise
        self.stopped = threading.Event()
        self.thread = threading.Thread(target=self._serve, daemon=True)
        self.thread.start()

    def _serve(self):
        network = self.adapter.network
        last = {}
        while not self.stopped.is_set():
            try:
                data, peer = self.sock.recvfrom(128)
                if (not data.startswith(_PREFIX + b"?") or len(data) != len(_PREFIX) + 17
                        or not local_ip(peer[0]) or ipaddress.IPv4Address(peer[0]) not in network):
                    continue
                now = time.monotonic()
                if now - last.get(peer[0], -1) < .5:
                    continue
                if len(last) >= 256:
                    last.clear()
                last[peer[0]] = now
                self.sock.sendto(_PREFIX + b"!" + data[-16:] + str(self.tcp_port).encode("ascii"), peer)
            except (TimeoutError, ConnectionResetError):
                continue
            except OSError:
                break

    def close(self):
        self.stopped.set()
        self.sock.close()
        self.thread.join(timeout=.5)


def find_rooms(interfaces=None, udp_port=FIND_PORT, duration=1.1):
    """One explicit discovery request per active interface, with a fresh nonce."""
    nonce = secrets.token_bytes(16)
    head = _PREFIX + b"!" + nonce
    found = set()
    if interfaces is None:
        interfaces = [a for a in adapters() if not a.loopback]
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        sock.bind(("", 0))
        for a in interfaces:
            try:
                target = a.address if a.loopback else str(a.network.broadcast_address)
                if a.loopback or (a.network.prefixlen < 31 and local_ip(target)):
                    sock.sendto(_PREFIX + b"?" + nonce, (target, udp_port))
            except OSError:
                continue
        end = time.monotonic() + duration
        while time.monotonic() < end and len(found) < 32:
            sock.settimeout(max(.01, end - time.monotonic()))
            try:
                data, (address, _) = sock.recvfrom(128)
            except TimeoutError:
                break
            except (ConnectionResetError, ConnectionRefusedError):
                continue
            if data.startswith(head) and local_ip(address) and any(
                    ipaddress.IPv4Address(address) in a.network for a in interfaces):
                try:
                    port = port_number(data[len(head):].decode("ascii"))
                except ValueError:
                    continue
                found.add(f"{address}:{port}")
    return sorted(found)
