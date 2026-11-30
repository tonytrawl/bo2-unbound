"""Exercise publisher discovery, variable file lists, and fail-closed integrity checks."""
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

spec=importlib.util.spec_from_file_location("feed",Path(__file__).resolve().parents[1]/"tools/update_starpad_feed.py")
feed=importlib.util.module_from_spec(spec);spec.loader.exec_module(feed)

class FeedTests(unittest.TestCase):
    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory();self.root=Path(self.temporary.name)
        (self.root/"content/catalogs").mkdir(parents=True)
        (self.root/"workshop-starpad-release.txt").write_text("# UNBOUND_PLUGIN_RELEASE_V1\nSTARPAD|831|v0.8.31|old|"+"a"*64+"|1\n")
        (self.root/"content/catalogs/starpad-catalog.txt").write_text("APP|STARPAD|StarPad|Priception|Approved description|"+feed.FEED+"|https://github.com/Unbound-Project/StarPad-Releases|"+feed.APP+","+feed.PLUGIN+"\n")
    def tearDown(self):
        self.temporary.cleanup()
    def release(self,tag,paths):
        archive=self.root/"package.zip"
        with zipfile.ZipFile(archive,"w",zipfile.ZIP_DEFLATED) as z:
            for path in paths:z.writestr(path,(tag+path).encode())
        digest=hashlib.sha256(archive.read_bytes()).hexdigest()
        return {"tag_name":tag,"draft":False,"prerelease":False,"assets":[{"name":f"StarPad-{tag}.zip","size":archive.stat().st_size,"digest":"sha256:"+digest,"browser_download_url":f"https://github.com/{feed.REPO}/releases/download/{tag}/StarPad-{tag}.zip"}]},archive
    def test_grow_shrink_and_idempotence(self):
        paths=[feed.APP,feed.PLUGIN,"wiiu/achievements/lists/achievements.json"]
        for tag,add in (("v0.8.32",["wiiu/achievements/popup/icons/a.pak"]),("v0.8.33",["wiiu/achievements/popup/icons/a.pak","wiiu/achievements/popup/new.tex"]),("v0.8.34",[])):
            release,archive=self.release(tag,paths+add)
            self.assertTrue(feed.generate(self.root,release,archive))
            self.assertFalse(feed.generate(self.root,release,archive))
            rows=(self.root/"workshop-starpad-release.txt").read_text().splitlines()
            self.assertEqual(sum(row.startswith("FILE|") for row in rows),len(paths+add))
            self.assertEqual((self.root/"content/catalogs/starpad-release.txt").read_bytes(),(self.root/"workshop-starpad-release.txt").read_bytes())
    def test_reject_bad_packages_without_changing_feed(self):
        before=(self.root/"workshop-starpad-release.txt").read_bytes()
        for bad in ("wiiu/achievements/users/progress.txt","wiiu/apps/Unbound-HQ.wuhb","wiiu/achievements/lists/../users/x.txt",feed.APP.upper()):
            release,archive=self.release("v0.8.32",[feed.APP,feed.PLUGIN,bad])
            with self.assertRaises(ValueError):feed.generate(self.root,release,archive)
            self.assertEqual(before,(self.root/"workshop-starpad-release.txt").read_bytes())
        release,archive=self.release("v0.8.32",[feed.APP,feed.PLUGIN]);release["assets"][0]["digest"]="sha256:"+"0"*64
        with self.assertRaises(ValueError):feed.generate(self.root,release,archive)
        self.assertEqual(before,(self.root/"workshop-starpad-release.txt").read_bytes())
        release,archive=self.release("v0.8.30",[feed.APP,feed.PLUGIN])
        with self.assertRaises(ValueError):feed.generate(self.root,release,archive)

if __name__=="__main__":unittest.main()
