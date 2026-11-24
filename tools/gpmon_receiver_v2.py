#!/usr/bin/env python3
"""GPMon v2 receiver (reference, PC/phone side). Pure stdlib, no deps.
Listens TCP 9100, accepts v2 frames (46-byte header, CRC header+payload) and
v1 frames (35-byte header) for migration, dedups on (device_id, seq),
logs JSON lines, ACKs: v2 -> 26-byte ACK with CRC, v1 -> 20-byte ACK no CRC.
Usage: python3 gpmon_receiver_v2.py [--port 9100] [--log gpmon.log]
NOT hardware-tested against a real board — mock frames se test karo.
"""
import argparse, binascii, json, socket, struct, sys, time

def crc32(b):
    return binascii.crc32(b) & 0xFFFFFFFF

def read_exact(conn, n):
    buf = b""
    while len(buf) < n:
        chunk = conn.recv(n - len(buf))
        if not chunk:
            return None
        buf += chunk
    return buf

def decode_payload(p):
    def b(n):
        return p[n-1] if len(p) >= n else None
    d = {}
    if b(2) is not None: d["grid_v"] = b(2)
    if b(9) is not None: d["ac_v"] = b(9)
    if b(10) is not None and b(11) is not None: d["load_pct"] = b(10)*256+b(11)
    if b(15) is not None and b(16) is not None and b(26) is not None:
        d["spv_v"] = (b(16)*256+b(15))*b(26)/10
        if b(17) is not None:
            d["spv_i"] = b(17)/10; d["spv_w"] = d["spv_v"]*d["spv_i"]
    if b(20) is not None and b(21) is not None and b(26) is not None:
        d["batt_v"] = (b(21)*256+b(20))*b(26)/100
        if b(22) is not None:
            d["charge_i"] = b(22)/10; d["charge_w"] = d["batt_v"]*d["charge_i"]
    if b(12) is not None: d["status"] = b(12)
    if b(19) is not None: d["charging_state"] = b(19)
    return d

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=9100)
    ap.add_argument("--log", default="gpmon.log")
    a = ap.parse_args()
    seen = set()
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("0.0.0.0", a.port)); srv.listen(5)
    print(f"GPMon v2 receiver on {a.port}, log {a.log}", flush=True)
    while True:
        conn, addr = srv.accept()
        print(f"conn {addr}", flush=True)
        try:
            while True:
                hdr = read_exact(conn, 6)
                if hdr is None: break
                if hdr[:4] != b"GPM1": print("bad magic, closing", flush=True); break
                ver, typ = hdr[4], hdr[5]
                if ver == 2 and typ == 1:
                    rest = read_exact(conn, 40)
                    if rest is None: break
                    full = hdr + rest
                    flags, src = full[6], full[7]
                    dev = full[8:12].hex(); seq = struct.unpack(">I", full[12:16])[0]
                    ln = struct.unpack(">H", full[16:18])[0]
                    dropped = struct.unpack(">H", full[18:20])[0]
                    total = struct.unpack(">H", full[20:22])[0]
                    epoch = struct.unpack(">Q", full[22:30])[0]
                    first_us = struct.unpack(">Q", full[30:38])[0]
                    h_crc = struct.unpack(">I", full[38:42])[0]
                    p_crc = struct.unpack(">I", full[42:46])[0]
                    if h_crc != crc32(full[:38]): print("bad header CRC", flush=True); break
                    payload = read_exact(conn, ln) if ln else b""
                    if payload is None or (ln and crc32(payload) != p_crc): print("bad payload CRC", flush=True); break
                    key = (dev, seq)
                    ack = b"GPM1" + bytes([2, 2]) + full[8:12] + struct.pack(">I", seq) + struct.pack(">Q", int(time.time()))
                    ack += struct.pack(">I", crc32(ack))
                    conn.sendall(ack)
                    if key in seen: continue
                    seen.add(key)
                    rec = {"device_id": dev, "seq": seq, "source_id": src, "flags": flags,
                           "dropped_before": dropped, "total_length": total, "epoch": epoch,
                           "first_us": first_us, "payload_hex": payload.hex(),
                           "decoded": decode_payload(payload), "received_epoch": int(time.time())}
                    with open(a.log, "a") as f: f.write(json.dumps(rec) + "\n")
                    print(f"v2 seq={seq} dev={dev} len={ln}", flush=True)
                elif ver == 1 and typ == 1:
                    rest = read_exact(conn, 29)
                    if rest is None: break
                    full = hdr + rest
                    seq = struct.unpack(">I", full[6:10])[0]; dev = full[10:12].hex()
                    ln = struct.unpack(">H", full[13:15])[0]
                    payload = read_exact(conn, ln) if ln else b""
                    if payload is None: break
                    ack = b"GPM1" + bytes([1, 2]) + full[10:12] + struct.pack(">I", seq) + struct.pack(">Q", int(time.time()))
                    conn.sendall(ack)
                    key = (dev, seq)
                    if key in seen: continue
                    seen.add(key)
                    with open(a.log, "a") as f:
                        f.write(json.dumps({"v": 1, "device_id": dev, "seq": seq, "payload_hex": payload.hex(), "decoded": decode_payload(payload)}) + "\n")
                    print(f"v1 seq={seq} dev={dev}", flush=True)
                else:
                    print(f"unknown ver={ver} type={typ}", flush=True); break
        except Exception as e:
            print(f"conn error: {e}", flush=True)
        finally:
            conn.close()

if __name__ == "__main__":
    main()
