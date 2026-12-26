"""Run from the repository root with python -m unittest coop.lan.test_desktop."""
import unittest

from coop.lan.discovery import Adapter, Responder, adapters, find_rooms, invitation, local_ip


class LobbyTest(unittest.TestCase):
    def test_address_selection(self):
        available = adapters()
        self.assertEqual(available[-1].address, '127.0.0.1')
        self.assertTrue(all(local_ip(a.address) for a in available))
        self.assertTrue(local_ip('100.82.10.8'))
        self.assertFalse(local_ip('100.128.0.1'))
        self.assertEqual(str(Adapter('LAN', '192.168.9.17', '255.255.255.0').network.broadcast_address),
                         '192.168.9.255')

    def test_invite(self):
        self.assertEqual(invitation('192.168.5.1：52525#abcdef', 'stale'), ('192.168.5.1', 52525, 'ABCDEF'))
        self.assertEqual(invitation(' 10.8.0.8 ', '234567'), ('10.8.0.8', 28765, '234567'))
        for address in ('0.0.0.0', '8.8.8.8', 'localhost', '224.0.0.1', '192.168.1.1:0',
                        '192.168.1.1:65536', '10.0.1.1:123#123', '10.1.1.1#invalid'):
            with self.subTest(address=address), self.assertRaises(ValueError):
                invitation(address, 'ABCDEF')

    def test_local_discovery_and_fallback(self):
        interface = adapters()[-1]
        server = Responder(interface, 30012, udp_port=0)
        try:
            self.assertEqual(find_rooms([interface], server.udp_port, .2), ['127.0.0.1:30012'])
        finally:
            server.close()
        self.assertEqual(find_rooms([interface], server.udp_port, .1), [])


if __name__ == '__main__':
    unittest.main()
