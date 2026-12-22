import struct
def nmea(body):
    c=0
    for ch in body: c^=ord(ch)
    return f"${body}*{c:02X}"
def fletcher(b):
    a=bb=0
    for x in b: a=(a+x)&0xFF; bb=(bb+a)&0xFF
    return bytes([a,bb])
def ubx(cls,mid,payload):
    body=bytes([cls,mid])+struct.pack('<H',len(payload))+payload
    return (b'\xb5\x62'+body+fletcher(body)).hex(' ').upper()
def ally(cls,mid,payload):
    body=bytes([cls,mid])+struct.pack('<H',len(payload))+payload
    return (b'\xf1\xd9'+body+fletcher(body)).hex(' ').upper()
def sky(payload):
    cs=0
    for x in payload: cs^=x
    return (b'\xa0\xa1'+struct.pack('>H',len(payload))+payload+bytes([cs])+b'\r\n').hex(' ').upper()
print("== verify against manual examples")
for b in ["PQTMCFGUART,W,115200","PQTMSAVEPAR","PQTMVERNO","PQTMCFGMSGRATE,W,GGA,1","PQTMCFGRCVRMODE,W,2","PQTMCFGFIXRATE,W,1000","PQTMCFGPPP,W,1,2,120,0.10,0.15","PAIR864,0,0,115200","PAIR062,0,3","PAIR050,1000","PAIR513","PQTMCFGBLD,W,1.000","PQTMCFGMSGRATE,W,PQTMPPPNAV,1,1"]:
    print(nmea(b))
print(ally(0x0A,0x04,b''), "(doc: F1 D9 0A 04 00 00 0E 34)")
print(ally(0x06,0x00,bytes([0,0,0,0])+struct.pack('<I',115200)), "(doc: ...C2 01 00 D1 E0)")
print(ally(0x06,0x01,bytes([0xF0,0x04,0x02])), "(doc GSV: F1 D9 06 01 03 00 F0 04 02 00 19)")
print(ally(0x06,0x09,struct.pack('<II',0,3)), "(doc: ...1A 07)")
print(sky(bytes([0x02,0x00])), "(doc A0 A1 00 02 02 00 02 0D 0A)")
print(sky(bytes([0x64,0x3B,0x47,0x47,0x41,0x01,0x01])), "(doc ...1E 0D 0A)")
print(sky(bytes([0x0E,0x01,0x00])), "(doc ...0F 0D 0A)")
print(ubx(0x0A,0x04,b''), "(UBX MON-VER poll)")
print("== new strings")
for b in ["PQTMCFGRCVRMODE,W,1","PQTMCFGFIXRATE,W,200","PQTMCFGFIXRATE,W,100","PQTMCFGMSGRATE,W,RMC,1","PQTMCFGMSGRATE,W,GSA,1","PQTMCFGMSGRATE,W,GST,1","PQTMCFGMSGRATE,W,1,1,GGA,1","PQTMCFGMSGRATE,W,1,1,GST,1","PQTMCFGPPP,W,2,1,120,0.10,0.15","PQTMCFGPPP,W,0","PQTMCFGPPP,R","PQTMCFGUART,W,460800","PQTMCFGUART,W,1,460800","PQTMCFGUART,W,1,115200","PQTMCFGMSGRATE,W,PQTMTAR,1,1","PQTMCFGNAVMODE,R","PQTMCFGRCVRMODE,R",
          "PAIR864,0,0,460800","PAIR062,0,1","PAIR062,4,1","PAIR062,2,1","PAIR062,2,0","PAIR062,3,0","PAIR062,1,0","PAIR062,5,0","PAIR050,200","PAIR050,100","PAIR382,1","PAIR003","PAIR002"]:
    print(nmea(b))
def valset(layers, items):
    p=bytes([0x00,layers,0,0])
    for key,fmt,val in items: p+=struct.pack('<I',key)+struct.pack('<'+fmt,val)
    return ubx(0x06,0x8A,p)
print("VALSET UART1 baud 115200 RAM+BBR+Flash:", valset(0x07,[(0x40520001,'I',115200)]))
print("VALSET GGA/RMC/GSA/GST UART1=1:", valset(0x07,[(0x209100bb,'B',1),(0x209100ac,'B',1),(0x209100c0,'B',1),(0x209100d4,'B',1)]))
print("VALSET RATE-MEAS 200ms:", valset(0x07,[(0x30210001,'H',200)]))
print("VALSET NAVCOR-ENABLE_GAL_HAS=1:", valset(0x07,[(0x100d0002,'B',1)]))
print("ally GGA period1:", ally(0x06,0x01,bytes([0xF0,0x00,0x01])))
print("ally UART0 460800:", ally(0x06,0x00,bytes([0,0,0,0])+struct.pack('<I',460800)))
print("sky baud COM1 460800 SRAM+FLASH:", sky(bytes([0x05,0x00,0x07,0x01])))
print("sky baud COM1 115200 SRAM+FLASH:", sky(bytes([0x05,0x00,0x05,0x01])))
print("sky rate 5Hz flash:", sky(bytes([0x0E,0x05,0x01])))
for n in [b"GGA",b"RMC",b"GSA",b"GST"]:
    print("sky NMEA",n, sky(bytes([0x64,0x3B])+n+bytes([0x01,0x01])))
