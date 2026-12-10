"""ALZ2 and raw-LZ4 round trips, malformed inputs and independent decoding."""
from pathlib import Path
import ctypes, ctypes.util, random, shutil, struct, subprocess, sys, tempfile, unittest
import hashlib
import zlib
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from packed_catalog import BLOCK, HEADER_BYTES, catalog_header, compress_block, decompress_block, pack_catalog, unpack_catalog

@unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
class PackedTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary=tempfile.TemporaryDirectory()
        target=Path(cls.temporary.name)/'packed.so'
        subprocess.run(['cc','-shared','-fPIC','-O1','-std=c99','-Wall','-Wextra','-Werror',
            '-I','amiga/include','amiga/src/alf_lz4.c','amiga/src/alf_packed.c',
            'amiga/src/alf_catalog.c','amiga/src/alf_adf.c','amiga/tests/packed_host.c','-o',str(target)],
            cwd=ROOT,check=True,capture_output=True,text=True)
        cls.lib=ctypes.CDLL(str(target))
        cls.lib.alf_lz4_decode.argtypes=[ctypes.c_void_p,ctypes.c_uint32,ctypes.c_void_p,ctypes.c_uint32]
        cls.lib.alf_lz4_decode.restype=ctypes.c_int
        cls.lib.alf_test_packed.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_size_t,ctypes.c_size_t,ctypes.POINTER(ctypes.c_uint)]
        cls.lib.alf_test_packed.restype=ctypes.c_int
    @classmethod
    def tearDownClass(cls): cls.temporary.cleanup()
    def decode(self,packed,size):
        source=ctypes.create_string_buffer(b'X'+packed)
        dest=ctypes.create_string_buffer(bytes([0xa5])+bytes(size)+bytes([0x5a]))
        status=self.lib.alf_lz4_decode(ctypes.byref(source,1),len(packed),ctypes.byref(dest,1),size)
        self.assertEqual(dest.raw[0],0xa5); self.assertEqual(dest.raw[size+1],0x5a)
        return status,dest.raw[1:size+1]
    def stream(self,data,chunk=512,capacity=4096):
        source=ctypes.create_string_buffer(data); parsed=ctypes.c_uint()
        status=self.lib.alf_test_packed(source,len(data),chunk,capacity,ctypes.byref(parsed))
        return status,parsed.value
    def test_catalog_identifier_is_host_generated_and_header_is_bounded(self):
        a = b'ALF3\n'
        b = b'ALF3\n\n'
        packed = pack_catalog(a)
        self.assertEqual(catalog_header(packed)[2], hashlib.sha256(a).digest())
        self.assertNotEqual(catalog_header(packed)[2], catalog_header(pack_catalog(b))[2])
        self.assertEqual(catalog_header(packed[:HEADER_BYTES]), catalog_header(packed))
        with self.assertRaises(ValueError): catalog_header(packed[:HEADER_BYTES-1])
        changed = bytearray(packed)
        changed[12] ^= 1
        with self.assertRaises(ValueError): catalog_header(changed)
        changed[:4] = b'ALZ1'
        struct.pack_into('>I', changed, 60, zlib.crc32(changed[:60]))
        with self.assertRaises(ValueError): catalog_header(changed)

    def test_roundtrip_overlap_alignment_and_extensions(self):
        rng=random.Random(582)
        cases=[b'',b'A',b'ABCDE',bytes(range(256))*64,rng.randbytes(BLOCK)]
        cases += [(b'ABCDE'[:n]*BLOCK)[:BLOCK] for n in range(1,6)]
        for raw in cases:
            packed=compress_block(raw)
            self.assertEqual(decompress_block(packed,len(raw)),raw)
            self.assertEqual(self.decode(packed,len(raw)),(0,raw))
    def test_compressor_matches_independent_lz4_library(self):
        location=ctypes.util.find_library('lz4')
        if not location: self.skipTest('independent liblz4 unavailable')
        lib=ctypes.CDLL(location)
        fn=lib.LZ4_decompress_safe;fn.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_int,ctypes.c_int];fn.restype=ctypes.c_int
        for raw in [b'hello',b'A'*BLOCK,b'ABC'*3000,bytes(range(256))*64,random.Random(95).randbytes(BLOCK)]:
            packed=compress_block(raw);source=ctypes.create_string_buffer(packed);output=ctypes.create_string_buffer(len(raw))
            self.assertEqual(fn(source,output,len(packed),len(raw)),len(raw));self.assertEqual(output.raw,raw)
    def test_stream_boundaries_crc_capacity_and_plaintext_rejection(self):
        line=b'Game|GAME|DISK1.ADF|1|12345678|22|abcdef01|ACTION|1991|0\n'
        raw=b'ALF3\n'+line*700;packed=pack_catalog(raw)
        self.assertEqual(unpack_catalog(packed),raw)
        for chunk in [1,2,7,11,12,13,31,63,64,65,511,512,513,16384]: self.assertEqual(self.stream(packed,chunk),(700,700))
        self.assertEqual(self.stream(packed,capacity=699)[0],-1)
        self.assertEqual(self.stream(raw)[0],-1)
        bad=bytearray(packed);bad[HEADER_BYTES+4]^=1
        self.assertEqual(self.stream(bytes(bad)),(-1,0)) # bad first CRC never feeds parser
        for data in [packed[:-1],packed+b'X',b'',packed[:12],packed[:19]]:
            self.assertEqual(self.stream(data)[0],-1)
        for offset in [0,4,8,10,12,44,60,HEADER_BYTES,HEADER_BYTES+2]:
            bad=bytearray(packed);bad[offset]^=0xff;self.assertEqual(self.stream(bytes(bad))[0],-1)
    def test_decoder_random_malformed_input_and_bounds(self):
        rng=random.Random(93)
        for _ in range(4000):
            packed=rng.randbytes(rng.randrange(1,45));size=rng.randrange(45)
            try: expected=decompress_block(packed,size)
            except ValueError: self.assertEqual(self.decode(packed,size)[0],-1)
            else: self.assertEqual(self.decode(packed,size),(0,expected))
        for packed in [b'\x00\x00\x00',b'\x00\x01\x00',b'\xf0',b'\xf0\xff',b'\x10A\x01',b'\x10A\x01\x00']:
            self.assertEqual(self.decode(packed,32)[0],-1)
    def test_full_size_container_and_writer_limits(self):
        raw=bytes(range(256))*(BLOCK*32//256)
        packed=pack_catalog(raw);self.assertEqual(unpack_catalog(packed),raw)
        line=b'Game|GAME|DISK1.ADF|1|12345678|22|abcdef01|ACTION|1991|0\n'
        largest=b'ALF3\n'+line
        largest += b'\n'*(512*1024-len(largest))
        self.assertEqual(self.stream(pack_catalog(largest)),(1,1))
        for data in [b'',raw+b'X']:
            with self.assertRaises(ValueError):pack_catalog(data)
