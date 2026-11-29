import pathlib, subprocess, tempfile, unittest, hashlib
ROOT=pathlib.Path(__file__).resolve().parents[1]
class TestLauncher(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory()
        cls.bin=pathlib.Path(cls.tmp.name)/"preflight"
        subprocess.run(["c++","-std=c++11","-Wall","-Wextra","-Werror","-O2",str(ROOT/"src/launcher.cpp"),"-o",str(cls.bin)],check=True)
    @classmethod
    def tearDownClass(cls): cls.tmp.cleanup()
    def setUp(self):
        temp=tempfile.TemporaryDirectory(); self.addCleanup(temp.cleanup)
        self.root=pathlib.Path(temp.name)
        for name,data in {"data/linux/boot/bzImage":b"\0"*0x202+b"HdrS"+b"\0"*20,"data/linux/boot/initramfs.cpio.gz":b"\x1f\x8b"+b"\0"*12,"data/linux/boot/bootargs.txt":b"quiet\n","user/home/nobara-ps4-rootfs.tar.xz":b"\xfd7zXZ\0"+b"\0"*20,"data/payloads/linux-2048mb-14.02.bin":b"TEST_ONLY_NOT_EXECUTABLE".ljust(538048,b"\0")}.items():
            p=self.root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(data)
    def run_app(self,selected=None): return subprocess.run([str(self.bin),str(self.root)]+([str(selected)] if selected else []),capture_output=True,text=True)
    def check_bad(self,path,data=None):
        p=self.root/path
        if data is None:p.unlink()
        else:p.write_bytes(data)
        self.assertEqual(self.run_app().returncode,1)
    def test_good(self):
        r=self.run_app();self.assertEqual(r.returncode,0);self.assertIn("nenhum payload",r.stdout)
    def test_kernel(self): self.check_bad("data/linux/boot/bzImage",b"x"*1024)
    def test_initramfs(self): self.check_bad("data/linux/boot/initramfs.cpio.gz",b"bad")
    def test_args(self): self.check_bad("data/linux/boot/bootargs.txt")
    def test_rootfs_missing(self): self.check_bad("user/home/nobara-ps4-rootfs.tar.xz")
    def test_rootfs_bad(self): self.check_bad("user/home/nobara-ps4-rootfs.tar.xz",b"not xz")
    def test_installed(self):
        (self.root/"user/home/nobara-ps4-rootfs.tar.xz").unlink()
        (self.root/"user/home/nobara-ps4.img").write_bytes(b"\0"*1080+b"\x53\xef")
        self.assertEqual(self.run_app().returncode,0)
    def test_empty_payload(self): self.check_bad("data/payloads/linux-2048mb-14.02.bin",b"")
    def test_large_payload(self):
        with (self.root/"data/payloads/linux-2048mb-14.02.bin").open("wb") as f:f.truncate(4*1024*1024+1)
        self.assertEqual(self.run_app().returncode,1)
    def test_old_firmware_payload_not_accepted(self):
        p=self.root/"data/payloads/linux-2048mb-14.02.bin"
        p.rename(p.with_name("linux-2048mb.bin"))
        self.assertEqual(self.run_app().returncode,1)
    def test_wrong_size(self): self.check_bad("data/payloads/linux-2048mb-14.02.bin",b"x"*345472)
    def test_missing_diagnostic(self):
        (self.root/"user/home/nobara-ps4-rootfs.tar.xz").unlink()
        r=self.run_app()
        self.assertEqual(r.returncode,1)
        self.assertIn("NOBARA ROOTFS XZ: AUSENTE",r.stdout)
        self.assertIn("PAYLOAD 14.02: OK",r.stdout)
    def test_invalid_diagnostic(self):
        (self.root/"user/home/nobara-ps4-rootfs.tar.xz").write_bytes(b"x"*32)
        r=self.run_app()
        self.assertEqual(r.returncode,1)
        self.assertIn("NOBARA ROOTFS XZ: INVALIDO ASSINATURA",r.stdout)
    def test_all_failures_reported(self):
        (self.root/"data/linux/boot/bootargs.txt").unlink()
        (self.root/"data/linux/boot/bzImage").write_bytes(b"x"*1024)
        r=self.run_app()
        self.assertEqual(r.returncode,1)
        self.assertIn("BZIMAGE: INVALIDO ASSINATURA",r.stdout)
        self.assertIn("BOOTARGS: AUSENTE",r.stdout)
    def test_gzip_rootfs(self):
        (self.root/"user/home/nobara-ps4-rootfs.tar.xz").unlink()
        (self.root/"user/home/nobara-ps4-rootfs.tar.gz").write_bytes(b"\x1f\x8b"+b"\0"*20)
        self.assertEqual(self.run_app().returncode,0)
    def test_bzip2_rootfs(self):
        (self.root/"user/home/nobara-ps4-rootfs.tar.xz").unlink()
        (self.root/"user/home/nobara-ps4-rootfs.tar.bz2").write_bytes(b"BZh"+b"\0"*20)
        self.assertEqual(self.run_app().returncode,0)
    def test_manual_supported(self):
        path=self.root/"user/home/nobara-alt-ps4-rootfs.tar.xz"
        (self.root/"user/home/nobara-ps4-rootfs.tar.xz").rename(path)
        self.assertEqual(self.run_app(path).returncode,0)
    def test_manual_unsupported_location(self):
        path=self.root/"data/nobara-ps4-rootfs.tar.xz"
        (self.root/"user/home/nobara-ps4-rootfs.tar.xz").rename(path)
        r=self.run_app(path)
        self.assertEqual(r.returncode,1)
        self.assertIn("CAMINHO MULTIBOOT: FORA",r.stdout)
    def test_manual_corrupt_image(self):
        path=self.root/"user/home/nobara-alt-ps4.img"
        path.write_bytes(b"x"*2000)
        r=self.run_app(path)
        self.assertEqual(r.returncode,1)
        self.assertIn("ARQUIVO SELECIONADO: INVALIDO ASSINATURA",r.stdout)
    def test_payload_byte_count(self):
        r=self.run_app()
        self.assertEqual(r.returncode,0)
        self.assertIn("PAYLOAD 14.02: OK - 538048 B",r.stdout)
    def test_large_rootfs_byte_count(self):
        p=self.root/"user/home/nobara-ps4-rootfs.tar.xz"
        size=5*1024**3+17
        with p.open("r+b") as f: f.truncate(size)
        r=self.run_app()
        self.assertEqual(r.returncode,0)
        self.assertIn("NOBARA ROOTFS XZ: OK - %d B"%size,r.stdout)
    def test_sha256_vectors(self):
        p=self.root/"sha.bin"
        for n in (0,1,3,55,56,57,63,64,65,127,128,129,16383,16384,16385,1000000):
            blob=bytes((i*13+7)%256 for i in range(n));p.write_bytes(blob)
            r=subprocess.run([str(self.bin),"--sha256",str(p)],capture_output=True,text=True)
            self.assertEqual(r.returncode,0);self.assertEqual(r.stdout.strip(),hashlib.sha256(blob).hexdigest(),n)
    def test_sha256_known_abc(self):
        p=self.root/"abc";p.write_bytes(b"abc")
        r=subprocess.run([str(self.bin),"--sha256",str(p)],capture_output=True,text=True)
        self.assertEqual(r.stdout.strip(),"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
    def test_verify_rejects_dummy_files(self):
        r=subprocess.run([str(self.bin),"--verify",str(self.root)],capture_output=True,text=True)
        self.assertEqual(r.returncode,1)
        self.assertIn("SHA256 BETA8: BZ ERRO INIT ERRO ARGS ERRO PAYLOAD ERRO",r.stdout)
    def test_verify_rejects_missing_files(self):
        (self.root/"data/payloads/linux-2048mb-14.02.bin").unlink()
        r=subprocess.run([str(self.bin),"--verify",str(self.root)],capture_output=True,text=True)
        self.assertEqual(r.returncode,1);self.assertIn("PAYLOAD: DIVERGENTE",r.stdout)
    def test_no_payload_execution_code(self):
        source=(ROOT/"src/launcher.cpp").read_text()
        for marker in ("sceNetSend(","sceNetConnect(","static int launch(","state==3"):
            self.assertNotIn(marker,source)
if __name__=="__main__":unittest.main(verbosity=2)
