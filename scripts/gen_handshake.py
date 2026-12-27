#!/usr/bin/env python3
"""Generate known-answer WPA2 test vectors (reference oracle) for the ESP32
wpa_verify / handshake unit tests. Emits test/kat_vectors.h.

Reference crypto is implemented here in pure Python (hashlib/hmac); the C++
code under test must reproduce these exact values.
"""
import hashlib, hmac, struct, os

def pbkdf2_pmk(psk: bytes, ssid: bytes) -> bytes:
    return hashlib.pbkdf2_hmac('sha1', psk, ssid, 4096, 32)

def prf(key: bytes, label: bytes, data: bytes, nbytes: int) -> bytes:
    out = b''
    i = 0
    while len(out) < nbytes:
        out += hmac.new(key, label + b'\x00' + data + bytes([i]), hashlib.sha1).digest()
        i += 1
    return out[:nbytes]

def ptk(pmk, aa, sa, anonce, snonce):
    data = min(aa, sa) + max(aa, sa) + min(anonce, snonce) + max(anonce, snonce)
    return prf(pmk, b'Pairwise key expansion', data, 48)  # 384 bits for CCMP

def build_eapol_m2(snonce, mic_zero=True, replay=1):
    # EAPOL-Key (802.1X) frame, WPA2/RSN, message 2 of 4
    ver = 2            # 802.1X-2004
    ptype = 3          # EAPOL-Key
    desc = 2           # RSN key descriptor
    key_info = 0x010A  # ver=2, pairwise(bit3), MIC(bit8)
    key_len = 0
    body = b''
    body += bytes([desc])
    body += struct.pack('>H', key_info)
    body += struct.pack('>H', key_len)
    body += struct.pack('>Q', replay)
    body += snonce                 # 32 key nonce
    body += b'\x00' * 16           # key IV
    body += b'\x00' * 8            # key RSC
    body += b'\x00' * 8            # key ID / reserved
    body += b'\x00' * 16           # key MIC (zeroed for computation)
    key_data = b''                 # no key data in M2 (simplified)
    body += struct.pack('>H', len(key_data))
    body += key_data
    frame = bytes([ver, ptype]) + struct.pack('>H', len(body)) + body
    return frame  # MIC field at offset 4+1+2+2+8+32+16+8+8 = 81

MIC_OFFSET = 81

def build_eapol_m1_pmkid(anonce, pmkid, replay=1):
    # EAPOL-Key message 1 (AP->STA) carrying an RSN PMKID KDE in Key Data —
    # the clientless PMKID attack: the AP hands this out on association, so one
    # frame FROM THE AP is enough (no client M2 needed).
    ver, ptype, desc = 2, 3, 2
    key_info = 0x008A              # ver2, pairwise(bit3), ACK(bit7) -> message 1
    body  = bytes([desc]) + struct.pack('>H', key_info) + struct.pack('>H', 0)
    body += struct.pack('>Q', replay)
    body += anonce                # 32 key nonce
    body += b'\x00' * 16          # key IV
    body += b'\x00' * 8           # key RSC
    body += b'\x00' * 8           # reserved
    body += b'\x00' * 16          # key MIC (zero in M1)
    # RSN PMKID KDE: tag 0xDD, len 0x14, OUI 00-0F-AC, data-type 0x04, PMKID[16]
    kde = bytes([0xDD, 0x14, 0x00, 0x0F, 0xAC, 0x04]) + pmkid
    body += struct.pack('>H', len(kde)) + kde
    return bytes([ver, ptype]) + struct.pack('>H', len(body)) + body

def dot11_data(fc_flags, addr1, addr2, addr3, eapol):
    # non-QoS data frame: FC type=2(data) subtype=0
    fc = bytes([0x08, fc_flags])      # subtype/type byte, flags byte (toDS/fromDS)
    hdr = fc + b'\x00\x00' + addr1 + addr2 + addr3 + b'\x00\x00'
    llc = bytes([0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x88, 0x8E])
    return hdr + llc + eapol

def c_arr(name, data, typ='uint8_t'):
    body = ', '.join('0x%02x' % b for b in data)
    return 'static const %s %s[] = { %s };\n' % (typ, name, body)

def main():
    # --- PMK KAT (IEEE 802.11i test vector) ---
    exp_pmk = pbkdf2_pmk(b'password', b'IEEE')

    # --- synthetic handshake KAT ---
    kat_pass = b'testpass123'
    kat_ssid = b'TestNet'
    aa = bytes.fromhex('02aabbccddee')   # AP MAC
    sa = bytes.fromhex('061122334455')   # STA MAC
    anonce = bytes(range(32))            # 00..1f
    snonce = bytes(range(32, 64))        # 20..3f
    pmk = pbkdf2_pmk(kat_pass, kat_ssid)
    full_ptk = ptk(pmk, aa, sa, anonce, snonce)
    kck = full_ptk[:16]
    # M1/M2 of one round share the same replay counter (here 1); M3 uses the
    # next counter (2). The capture must pair ANonce<->SNonce by replay counter.
    eapol = bytearray(build_eapol_m2(snonce, replay=1))
    mic = hmac.new(kck, bytes(eapol), hashlib.sha1).digest()[:16]
    # store eapol WITH real mic (as captured); verify re-zeroes before computing
    eapol[MIC_OFFSET:MIC_OFFSET+16] = mic

    # M2 frame (STA->AP): toDS=1 -> flags 0x01
    m2 = dot11_data(0x01, aa, sa, aa, bytes(eapol))
    # M1 frame (AP->STA): fromDS=1 -> flags 0x02, carries ANonce, no MIC
    eapol_m1 = bytearray(build_eapol_m2(anonce, replay=1))  # same round as M2
    # patch key_info to M1 (ver2, pairwise, ACK bit7): 0x008A, and zero mic
    eapol_m1[5:7] = struct.pack('>H', 0x008A)
    eapol_m1[MIC_OFFSET:MIC_OFFSET+16] = b'\x00' * 16
    m1 = dot11_data(0x02, sa, aa, aa, bytes(eapol_m1))
    # M3 frame (AP->STA): also carries ANonce, replay = M2.replay + 1 (=2)
    eapol_m3 = bytearray(build_eapol_m2(anonce, replay=2))
    eapol_m3[5:7] = struct.pack('>H', 0x03CA)  # ver2+pairwise+install+ack+mic+secure
    eapol_m3[MIC_OFFSET:MIC_OFFSET+16] = b'\x00' * 16
    m3 = dot11_data(0x02, sa, aa, aa, bytes(eapol_m3))
    # DECOY M1: a DIFFERENT handshake round (different ANonce, replay 9). The
    # capture must NOT pair this stray ANonce with the real M2 (replay 1).
    anonce_b = bytes(range(64, 96))        # 40..5f, != real ANonce
    eapol_d = bytearray(build_eapol_m2(anonce_b, replay=9))
    eapol_d[5:7] = struct.pack('>H', 0x008A)
    eapol_d[MIC_OFFSET:MIC_OFFSET+16] = b'\x00' * 16
    decoy_m1 = dot11_data(0x02, sa, aa, aa, bytes(eapol_d))
    # DECOY from a DIFFERENT AP but the SAME replay counter (1) as the real M2.
    # In a busy channel many APs use low replay counters, so pairing by replay
    # counter alone would mis-pair this stray ANonce; pairing must also match the
    # AP (BSSID) the M2 is addressed to.
    other_ap = bytes.fromhex('02ffffffffff')
    eapol_o = bytearray(build_eapol_m2(anonce_b, replay=1))
    eapol_o[5:7] = struct.pack('>H', 0x008A)
    eapol_o[MIC_OFFSET:MIC_OFFSET+16] = b'\x00' * 16
    decoy_other_ap = dot11_data(0x02, sa, other_ap, other_ap, bytes(eapol_o))
    # M1 carrying a PMKID (AP->STA), for the clientless PMKID test
    kat_pmkid = bytes(range(0x80, 0x90))       # 16 bytes 80..8f
    eapol_pm = build_eapol_m1_pmkid(anonce, kat_pmkid, replay=1)
    pmkid_m1 = dot11_data(0x02, sa, aa, aa, eapol_pm)
    # a beacon (mgmt) frame that must be ignored by the EAPOL parser
    beacon = bytes([0x80, 0x00, 0x00, 0x00]) + b'\xff'*6 + aa + aa + b'\x00\x00' + b'\x00'*12

    out = ['#pragma once', '#include <stdint.h>',
           '// AUTO-GENERATED by scripts/gen_handshake.py — do not edit', '']
    out.append(c_arr('EXP_PMK', exp_pmk))
    out.append('#define KAT_PASS "%s"' % kat_pass.decode())
    out.append('#define KAT_SSID "%s"' % kat_ssid.decode())
    out.append(c_arr('KAT_APMAC', aa))
    out.append(c_arr('KAT_STAMAC', sa))
    out.append(c_arr('KAT_ANONCE', anonce))
    out.append(c_arr('KAT_SNONCE', snonce))
    out.append(c_arr('KAT_MIC', mic))
    out.append(c_arr('KAT_EAPOL2', bytes(eapol)))
    out.append('#define KAT_EAPOL2_LEN %d' % len(eapol))
    out.append('#define KAT_KEYVER 2')
    out.append(c_arr('M1_FRAME', m1)); out.append('#define M1_LEN %d' % len(m1))
    out.append(c_arr('M2_FRAME', m2)); out.append('#define M2_LEN %d' % len(m2))
    out.append(c_arr('M3_FRAME', m3)); out.append('#define M3_LEN %d' % len(m3))
    out.append(c_arr('DECOY_M1_FRAME', decoy_m1)); out.append('#define DECOY_M1_LEN %d' % len(decoy_m1))
    out.append(c_arr('DECOY_OTHER_AP_FRAME', decoy_other_ap)); out.append('#define DECOY_OTHER_AP_LEN %d' % len(decoy_other_ap))
    out.append(c_arr('KAT_PMKID', kat_pmkid))
    out.append(c_arr('PMKID_M1_FRAME', pmkid_m1)); out.append('#define PMKID_M1_LEN %d' % len(pmkid_m1))
    out.append(c_arr('BEACON_FRAME', beacon)); out.append('#define BEACON_LEN %d' % len(beacon))

    dst = os.path.join(os.path.dirname(__file__), '..', 'test', 'kat_vectors.h')
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, 'w') as f:
        f.write('\n'.join(out) + '\n')
    print('wrote', os.path.normpath(dst))
    print('EXP_PMK =', exp_pmk.hex())
    print('KAT MIC =', mic.hex())

if __name__ == '__main__':
    main()
