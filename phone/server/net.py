"""LAN address, port and certificate. Nothing here talks to the network."""
from __future__ import annotations

import datetime
import ipaddress
import os
import re
import socket
import ssl
import subprocess
from pathlib import Path

DEFAULT_PORT = 8765
PORT_TRIES = 20


def _interfaces():
    """[(name, ipv4)] of interfaces that are up, loopback excluded."""
    try:
        text = subprocess.run(["/sbin/ifconfig"], capture_output=True, text=True, timeout=5).stdout
    except (OSError, subprocess.SubprocessError):
        return []
    found, name, up = [], "", False
    for line in text.splitlines():
        head = re.match(r"^(\S+?): flags=\S*<([^>]*)>", line)
        if head:
            name, flags = head.group(1), head.group(2).split(",")
            up = "UP" in flags and "LOOPBACK" not in flags and "POINTOPOINT" not in flags
            continue
        inet = re.match(r"^\s+inet (\d+\.\d+\.\d+\.\d+) ", line)
        if inet and up:
            found.append((name, inet.group(1)))
    return found


def pick_address(interfaces):
    """The address a phone on the same Wi-Fi can reach.

    The default route is deliberately not used: with a VPN it points into the tunnel.
    en* are the real network cards; bridges belong to virtual machines (or to internet sharing, which is
    a fine second choice, because then the phone hangs off this Mac).
    """
    def rank(item):
        index, (name, ip) = item
        address = ipaddress.ip_address(ip)
        if address.is_link_local or address.is_loopback:
            return None
        private = address.is_private
        return (not private, not name.startswith("en"), index)

    ranked = [(rank(item), item[1][1]) for item in enumerate(interfaces)]
    ranked = sorted(r for r in ranked if r[0] is not None)
    return ranked[0][1] if ranked else None


def lan_address():
    forced = os.environ.get("CHAOS_PHONE_HOST")
    return forced or pick_address(_interfaces())


def _in_use(port, address):
    # BSD lets a wildcard bind succeed next to somebody else's bind to one address, so ask first.
    for host in {"127.0.0.1", address or "127.0.0.1"}:
        with socket.socket() as probe:
            probe.settimeout(0.25)
            if probe.connect_ex((host, port)) == 0:
                return True
    return False


def open_port(address, first=DEFAULT_PORT):
    """A listening socket on 0.0.0.0 at `first` or the next free port."""
    for port in range(first, first + PORT_TRIES):
        if _in_use(port, address):
            continue
        sock = socket.socket()
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            sock.bind(("0.0.0.0", port))
            sock.listen(32)
        except OSError:
            sock.close()
            continue
        sock.setblocking(False)
        return sock
    return None


# ---------------------------------------------------------------- certificate

def _write_private(path: Path, data: bytes):
    """Never readable by others, not even for a moment."""
    temporary = path.with_suffix(".tmp")
    temporary.unlink(missing_ok=True)
    fd = os.open(temporary, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "wb") as out:
        out.write(data)
    os.replace(temporary, path)


def ensure_certificate(directory: Path, address: str):
    """Returns (cert, key) paths. The certificate is kept as long as it fits, because the phone has to
    accept the warning again whenever it changes."""
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
    from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID

    directory.mkdir(parents=True, exist_ok=True)
    os.chmod(directory, 0o700)
    cert_path, key_path = directory / "cert.pem", directory / "key.pem"
    now = datetime.datetime.now(datetime.timezone.utc)
    ip = ipaddress.ip_address(address)

    key = None
    if key_path.exists():
        os.chmod(key_path, 0o600)
        try:
            key = serialization.load_pem_private_key(key_path.read_bytes(), None)
            cert = x509.load_pem_x509_certificate(cert_path.read_bytes())
            names = cert.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
            if (ip in names.get_values_for_type(x509.IPAddress)
                    and cert.not_valid_after_utc > now + datetime.timedelta(days=7)
                    and cert.public_key() == key.public_key()):
                return cert_path, key_path
        except Exception:
            pass                        # damaged or missing: make a new one below
    if key is None:
        key = ec.generate_private_key(ec.SECP256R1())
        _write_private(key_path, key.private_bytes(serialization.Encoding.PEM,
                                                   serialization.PrivateFormat.PKCS8,
                                                   serialization.NoEncryption()))
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "Chaos Collection Phone")])
    alternatives = {ip, ipaddress.ip_address("127.0.0.1")}
    cert = (x509.CertificateBuilder()
            .subject_name(name).issuer_name(name).public_key(key.public_key())
            .serial_number(x509.random_serial_number())
            .not_valid_before(now - datetime.timedelta(days=1))
            .not_valid_after(now + datetime.timedelta(days=396))   # Apple refuses very long ones
            .add_extension(x509.SubjectAlternativeName(
                [x509.IPAddress(a) for a in sorted(alternatives, key=str)] + [x509.DNSName("localhost")]), False)
            .add_extension(x509.BasicConstraints(ca=False, path_length=None), True)
            .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), False)
            .sign(key, hashes.SHA256()))
    _write_private(cert_path, cert.public_bytes(serialization.Encoding.PEM))
    return cert_path, key_path


def tls_context(cert_path, key_path):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(cert_path, key_path)
    return context


def qr_rows(url):
    import segno
    code = segno.make(url, error="m", micro=False)
    return ["".join("1" if dark else "0" for dark in row) for row in code.matrix]
