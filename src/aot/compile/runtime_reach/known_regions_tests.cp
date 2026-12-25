// Source: bun-v1.5.0 src/aot/compile/runtime_reach/known_regions_tests.rs | Eco: decouple

pub struct KnownFile { version: u32, has_code: bool }

pub struct KnownRegions {
    files: std.AutoHashMap(u32, KnownFile),

    static fn init(allocator: std.mem.Allocator): KnownRegions {
        return KnownRegions{ files: std.AutoHashMap(u32, KnownFile).init(allocator) };
    }
    ~init() { _.files.deinit(); }

    fn forgetFilesLaidAgain(*_, currentVersion: *const fn (u32) u32) {
        let it = _.files.iterator();
        while (entry := it.next()) {
            if (currentVersion(entry.key_ptr.*) != entry.value_ptr.version) {
                * = _.files.remove(entry.key_ptr.*);
            }
        }
    }
}

fn scannedAt(version: u32): KnownFile { return KnownFile{ version: version, has_code: false }; }
fn versionForTest(file_id: u32): u32 { return if (file_id == 0) 2 else 1; }

pub fn testFileLaidAgainBehindScanIsKnownNoMore(allocator: std.mem.Allocator)! {
    const laid_again: u32 = 0;
    const laid_once: u32 = 1;
    let known = KnownRegions.init(allocator);
    known.files.put(laid_again, scannedAt(1))?;
    known.files.put(laid_once, scannedAt(1))?;
    known.forgetFilesLaidAgain(versionForTest);
    std.testing.expect(!known.files.contains(laid_again))?;
    std.testing.expect(known.files.contains(laid_once))?;
}
