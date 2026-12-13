"""ALFCACH3 descriptor/directory codec shared by prefill and native fixtures.

The 512-byte metadata CRC covers all block lengths. Bodies have no CRC on hits;
LZ4 framing, output bounds and prepared-record checks retain the rebuild policy.
"""
import struct
import zlib
from packed_catalog import BLOCK, compress_block, decompress_block
DESCRIPTOR0 = 6 * 22 * 512
DESCRIPTOR1 = DESCRIPTOR0 + 11 * 512
OFFSET = 24 * 22 * 512
STRIDE = 27 * 22 * 512
RECORD = struct.Struct('>24s9s13sIIHB10s5sBB')
MAX_BYTES = 4096 * RECORD.size
MAX_BLOCKS = 19


def padded(size):
    return (size+511)&~511


def pack_records(records, compressed=True):
    if len(records)>MAX_BYTES or len(records)%RECORD.size:
        raise ValueError('invalid prepared-record length')
    raw=records+bytes(padded(len(records))-len(records))
    body=bytearray();lengths=[]
    if compressed:
        for at in range(0,len(records),BLOCK):
            block=records[at:at+BLOCK];encoded=compress_block(block)
            if len(encoded)>=len(block):encoded=block
            lengths.append(len(encoded));body.extend(encoded);body.extend(bytes(padded(len(encoded))-len(encoded)))
    return (bytes(body),lengths) if compressed and len(body)<len(raw) else (raw,[])


def descriptor(slot,count,generation,identifier,lengths=None):
    lengths=lengths or []
    if len(lengths)>MAX_BLOCKS or any(not isinstance(n,int) or not 1<=n<=65535 for n in lengths):
        raise ValueError('invalid cache block directory')
    if slot not in (0,1) or not 0<=count<=4096 or not 1<=generation<=0xffffffff or len(identifier)!=32 or not any(identifier):
        raise ValueError('invalid cache descriptor identity/count')
    expanded=count*RECORD.size
    stored=sum(map(padded,lengths)) if lengths else padded(expanded)
    header=bytearray(512)
    struct.pack_into('>8s4I',header,0,b'ALFCACH3',3,RECORD.size,count,expanded)
    header[24:56]=identifier
    struct.pack_into('>6I',header,56,generation,0x434d4954,slot,int(bool(lengths)),stored,len(lengths))
    for i,n in enumerate(lengths):struct.pack_into('>H',header,80+i*2,n)
    struct.pack_into('>I',header,508,zlib.crc32(header[:508]))
    decode_descriptor(header,slot)
    return bytes(header)


def decode_descriptor(header,slot):
    if len(header)!=512:raise ValueError('truncated descriptor')
    magic,version,size,count,expanded=struct.unpack_from('>8s4I',header)
    generation,commit,bank,codec,stored,blocks=struct.unpack_from('>6I',header,56)
    lengths=list(struct.unpack_from('>19H',header,80))
    if (magic!=b'ALFCACH3' or version!=3 or size!=74 or count>4096 or expanded!=count*74
            or not any(header[24:56]) or not generation or commit!=0x434d4954 or bank!=slot or slot not in (0,1)
            or zlib.crc32(header[:508])!=struct.unpack_from('>I',header,508)[0]
            or any(header[118:508]) or blocks>MAX_BLOCKS or any(lengths[blocks:])):
        raise ValueError('invalid cache descriptor')
    if codec==0:
        if blocks or stored!=padded(expanded):raise ValueError('invalid raw storage')
    elif codec==1:
        if not expanded or blocks!=(expanded+BLOCK-1)//BLOCK or stored>=padded(expanded):raise ValueError('invalid compressed storage')
        for i,n in enumerate(lengths[:blocks]):
            if not 1<=n<=min(BLOCK,expanded-i*BLOCK):raise ValueError('invalid block length')
        if stored!=sum(map(padded,lengths[:blocks])):raise ValueError('invalid stored length')
    else:raise ValueError('unknown cache codec')
    return dict(count=count,expanded=expanded,stored=stored,codec=codec,lengths=lengths[:blocks],generation=generation,identifier=bytes(header[24:56]))


def image_records(image,slot=0):
    offset=(DESCRIPTOR0,DESCRIPTOR1)[slot]
    info=decode_descriptor(image[offset:offset+512],slot)
    body=image[OFFSET+slot*STRIDE:OFFSET+slot*STRIDE+info['stored']]
    if len(body)!=info['stored']:raise ValueError('truncated cache body')
    if not info['codec']:return body[:info['expanded']]
    records=bytearray();position=0
    for n in info['lengths']:
        raw=min(BLOCK,info['expanded']-len(records));payload=body[position:position+n]
        records.extend(payload if n==raw else decompress_block(payload,raw));position+=padded(n)
    return bytes(records)
