"""FM-1 USB watcher for Windows. No dependency installs, files, or device changes."""
import ctypes as c
import re
import struct
import sys
import time
import uuid

U32, PTR, STR = c.c_uint32, c.c_void_p, c.c_wchar_p
HUB = uuid.UUID("f18a0e88-c30c-11d0-8815-00a0c906bed8").bytes_le
GET_NODE, GET_PORT = 0x220408, 0x220448
LABELS = {
    "4C4A:8057": "UBOOT / ROM mode. Cancel any format prompt! Leave it powered on.",
    "4C4A:C755": "FM-1 stock USB candidate",
    "4D4A:4155": "M-VAVE update loader candidate",
    "4C4A:4155": "M-VAVE update loader candidate",
    "1209:0001": "Possible custom firmware (shared USB ID)",
    "1209:0002": "Possible Felucca / FM-1 update loader (shared USB ID)",
    "054C:0CE6": "DualSense USB cable test",
    "054C:0DF2": "DualSense Edge USB cable test",
}
STATUS = ("empty", "connected", "enumeration failed", "general failure",
          "overcurrent - disconnect device", "insufficient power",
          "insufficient bandwidth", "hub too deep", "legacy hub",
          "enumerating", "port resetting")
ID_PATTERN = re.compile(r"^USB\\VID_([0-9A-F]{4})&PID_([0-9A-F]{4})(?:&[^\\]*)?\\", re.I)


def log(message):
    now = time.time()
    print(time.strftime("%H:%M:%S", time.localtime(now)) +
          f".{int(now % 1 * 1000):03d}  {message}", flush=True)


def label(vidpid):
    if not vidpid or vidpid.startswith("0000:"):
        return "no valid USB ID yet"
    return (vidpid + " " + LABELS.get(vidpid, "")).strip()


def pnp_entries(entries):
    result = {}
    for item in entries:
        match = ID_PATTERN.match(item)
        # A composite device already has a parent USB entry.
        if match and "&MI_" not in match[0].upper():
            result[item] = ":".join(match.groups()).upper()
        elif item.upper().startswith("USB\\UNKNOWN"):
            result[item] = ""
    return result


def parse_node(data):
    # USB_NODE_INFORMATION (USB Hub), followed by the hub descriptor.
    if len(data) < 7 or data[:4] != bytes(4) or not data[6]:
        raise ValueError("invalid USB hub response")
    return data[6]


def parse_port(data, port):
    # usbioctl.h packs USB_NODE_CONNECTION_INFORMATION_EX on one-byte boundaries.
    if len(data) < 35 or struct.unpack_from("<I", data)[0] != port:
        raise ValueError("invalid USB port response")
    state = struct.unpack_from("<I", data, 31)[0]
    if state >= len(STATUS):
        raise ValueError("unsupported USB port response")
    vid, pid = struct.unpack_from("<HH", data, 12)
    valid = data[4:6] == b"\x12\x01" and vid != 0 and state != 0
    return state, f"{vid:04X}:{pid:04X}" if valid else ""


def bind(lib, name, result, *args):
    fn = getattr(lib, name)
    fn.argtypes, fn.restype = args, result
    return fn


def multistring(sizefn, listfn):
    # Device arrival/removal can change the length between calls.
    for _ in range(4):
        count = U32()
        if sizefn(c.byref(count)) or not 0 < count.value <= 4194304:
            continue
        buf = c.create_unicode_buffer(count.value)
        if listfn(buf, count.value) == 0:
            return [x for x in buf[:].split("\0") if x]
    raise OSError("USB list unavailable")


class Windows:
    def __init__(self):
        self.cfg = c.WinDLL("cfgmgr32.dll", use_last_error=True)
        self.size = bind(self.cfg, "CM_Get_Device_ID_List_SizeW", U32, PTR, STR, U32)
        self.ids = bind(self.cfg, "CM_Get_Device_ID_ListW", U32, STR, PTR, U32, U32)

    def present(self):
        flags = 0x101  # CM_GETIDLIST_FILTER_PRESENT | FILTER_ENUMERATOR
        return pnp_entries(multistring(
            lambda n: self.size(n, "USB", flags),
            lambda b, n: self.ids("USB", b, n, flags)))

    def enable_hubs(self):
        self.guid = c.create_string_buffer(HUB)
        self.hsize = bind(self.cfg, "CM_Get_Device_Interface_List_SizeW", U32,
                          PTR, PTR, STR, U32)
        self.hlist = bind(self.cfg, "CM_Get_Device_Interface_ListW", U32,
                          PTR, STR, PTR, U32, U32)
        kernel = c.WinDLL("kernel32.dll", use_last_error=True)
        self.open = bind(kernel, "CreateFileW", PTR, STR, U32, U32, PTR, U32, U32, PTR)
        self.close = bind(kernel, "CloseHandle", c.c_int, PTR)
        self.io = bind(kernel, "DeviceIoControl", c.c_int, PTR, U32,
                       PTR, U32, PTR, U32, PTR, PTR)

    def hub_paths(self):
        return multistring(lambda n: self.hsize(n, self.guid, None, 0),
                           lambda b, n: self.hlist(self.guid, None, b, n, 0))

    def query(self, handle, code, port=0):
        if code not in (GET_NODE, GET_PORT):
            raise ValueError("only USB status queries allowed")
        data = c.create_string_buffer(1024)
        struct.pack_into("<I", data, 0, port)
        received = U32()
        if not self.io(handle, code, data, len(data), data, len(data),
                       c.byref(received), None):
            raise OSError("hub query failed")
        return data.raw[:received.value]

    def scan_ports(self, paths):
        ports = {}
        failed = 0
        for path in paths:
            # Query-only access and OPEN_EXISTING. Never open any disks.
            handle = self.open(path, 0, 3, None, 3, 0, None)
            if handle in (None, PTR(-1).value):
                failed += 1
                continue
            try:
                nports = parse_node(self.query(handle, GET_NODE))
                for i in range(1, nports + 1):
                    try:
                        ports[path, i] = parse_port(self.query(handle, GET_PORT, i), i)
                    except (OSError, ValueError):
                        failed += 1
            except (OSError, ValueError):
                failed += 1
            finally:
                self.close(handle)
        return ports, failed


def pnp_changes(before, after):
    for key, value in after.items():
        if before is None:
            if value in LABELS:
                log("PnP present  " + label(value))
        elif key not in before:
            log("PnP added    " + label(value))
    for key, value in (before or {}).items():
        if key not in after:
            log("PnP removed  " + (value or "unknown USB device"))


def watch(api, stop):
    old_ids, old_ports, paths, hubs = None, {}, [], {}
    state, next_paths = {}, 0

    def note(key, msg):
        if state.get(key) != msg:
            log(msg)
            state[key] = msg

    try:
        api.enable_hubs()
        enabled = True
    except (AttributeError, OSError):
        enabled = False
        note("ports", "USB hub checks unavailable. Using Windows PnP only.")
    while not stop():
        try:
            ids = api.present()
            note("pnp", "Windows PnP monitoring active.")
            pnp_changes(old_ids, ids)
            old_ids = ids
        except (ValueError, OSError):
            note("pnp", "PnP query failed. Retrying. Silence is inconclusive.")
        if enabled:
            try:
                if time.monotonic() >= next_paths:
                    paths = api.hub_paths()
                    next_paths = time.monotonic() + 2
                    for path in paths:
                        hubs.setdefault(path, len(hubs) + 1)
                ports, errors = api.scan_ports(paths)
                msg = "USB hub checks unavailable. Relying on PnP."
                if ports:
                    msg = f"Monitoring {len(ports)} USB ports"
                    msg += " (partial coverage)." if errors else "."
                note("ports", msg)
                for key, item in ports.items():
                    previous = old_ports.get(key)
                    if item == previous:
                        continue
                    old_ports[key] = item
                    code, value = item
                    if previous is None and (not code or (code == 1 and value not in LABELS)):
                        continue
                    text = STATUS[code]
                    if code:
                        text += "  " + label(value)
                    log(f"Hub {hubs[key[0]]} port {key[1]}  {text}")
            except (AttributeError, ValueError, OSError):
                note("ports", "USB hub check failed. Retrying and using PnP.")
                next_paths = time.monotonic() + 2
                paths = []
        if "ready" not in state:
            note("ready", "Ready. Connect the cable test device, then try the FM-1.")
        time.sleep(0.1)


def main():
    if sys.platform != "win32":
        print("Run this watcher on the Windows PC connected to the FM-1.")
        return 1
    import msvcrt

    def stop():
        while msvcrt.kbhit():
            if msvcrt.getwch() in ("\r", "\n", "\x03"):
                return True
        return False

    print("FM-1 USB watcher | Read-only | Enter or Ctrl+C to stop")
    print("Cancel any Windows format or initialize prompt. Never format the FM-1.")
    print("Keep other USB devices still. Test the same cable and port with a")
    print("DualSense or a phone in file transfer mode, then disconnect that device.")
    print("Connect the charged FM-1 and switch it on. Watch for a new USB ID.")
    print("Polling can miss very short connections. Silence alone is inconclusive.")
    try:
        watch(Windows(), stop)
    except KeyboardInterrupt:
        pass
    except Exception as exc:
        print("Unable to monitor USB. No changes made.", type(exc).__name__)
        try:
            input("Press Enter to close.")
        except (KeyboardInterrupt, EOFError):
            pass
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
