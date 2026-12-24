"""Pinned Mini OS 1.16 integration, derived from Amoleo-OS's X5 bridge."""
import hashlib,struct
STOCK_SHA256='c6a8494d7c13e9fef4f96a09958d27eec1a63ccdef836e6e09b9399af30b8b39'
STUB=0x847c
LIMIT=0x8780
CALL=0x439a
BROWSER=0x30ec
def branch(at,to):
    offset=to-at-4
    return struct.pack('<HH',0xf000|((offset>>12)&0x7ff),0xf800|((offset>>1)&0x7ff))
def patch(stock,stub):
    if hashlib.sha256(stock).hexdigest()!=STOCK_SHA256:raise ValueError('Use the original Mini OS 1.16 GBAOS.gba')
    if len(stub)>LIMIT-STUB:raise ValueError('Mini bridge exceeds its reserved area')
    if stock[CALL:CALL+4]!=branch(CALL,BROWSER):raise ValueError('Unexpected native browser call')
    result=bytearray(stock)
    result[CALL:CALL+4]=branch(CALL,STUB)
    result[STUB:STUB+len(stub)]=stub
    return bytes(result)
