// Second half of tests\test_utils.cpp: storage, unlocker, permissions, images, metadata, archives.

static void StorageTests() {
    Put(L"stor\\big\\a.mp4", std::string(5000, 'a')); Put(L"stor\\big\\inner\\b.mp4", std::string(3000, 'b'));
    Put(L"stor\\small\\c.txt", std::string(10, 'c')); Put(L"stor\\old.zip", std::string(700, 'd'));
    HANDLE f = CreateFileW(P(L"stor\\old.zip").c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    const uint64_t past = NowFileTime() - 800ull * 864000000000ull;
    FILETIME ft{ static_cast<DWORD>(past), static_cast<DWORD>(past >> 32) };
    SetFileTime(f, nullptr, nullptr, &ft); CloseHandle(f);
    StorOptions o; o.topCount = 2;
    const StorReport r = AnalyzeStorage(P(L"stor"), o);
    Check(r.error.empty() && r.files == 4 && r.folders == 3 && r.bytes == 8710 && r.driveTotal > r.driveFree, "storage totals");
    const auto top = ChildFolders(r, r.root);
    Check(top.size() == 2 && NameOf(top[0].path) == L"big" && top[0].bytes == 8000 && top[0].files == 2 && top[1].bytes == 10, "folder sizes include sub-folders");
    Check(!r.allFolders.empty() && SamePath(r.allFolders[0].path, r.root) && r.allFolders[0].bytes == r.bytes, "the root folder equals the total");
    Check(r.largest.size() == 2 && NameOf(r.largest[0].path) == L"a.mp4" && NameOf(r.largest[1].path) == L"b.mp4", "largest files, only the requested number");
    Check(r.oldFiles == 1 && r.oldBytes == 700 && r.oldest.size() == 1, "old files");
    Check(r.recent.size() == 2 && NameOf(r.recent[0].path) != L"old.zip" && NameOf(r.recent[1].path) != L"old.zip", "recently changed files");
    Check(!r.byExtension.empty() && r.byExtension[0].key == L"mp4" && r.byExtension[0].files == 2 && r.byCategory[0].key == L"Videos", "type distribution");
    Check(Has(L"stor\\old.zip") && Has(L"stor\\big\\a.mp4"), "the analyzer changes nothing");
    std::atomic<bool> stop{ true };
    Check(!AnalyzeStorage(P(L"stor"), o, &stop).error.empty(), "storage cancel");
}

static void UnlockerTests() {
    Put(L"lock\\held.txt", "x");
    const std::wstring held = P(L"lock\\held.txt");
    const std::wstring eventName = L"Local\\ankh-util-hold-" + std::to_wstring(GetCurrentProcessId());
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, eventName.c_str());
    std::wstring cmd = L"\"" + SelfPath() + L"\" --hold \"" + held + L"\" " + eventName;
    STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { Check(false, "the holder process did not start"); return; }
    Check(WaitForSingleObject(ready, 10000) == WAIT_OBJECT_0, "the holder is ready");

    auto find = [&](const LockReport& r) -> const LockHolder* { for (const auto& h : r.holders) if (h.pid == pi.dwProcessId) return &h; return nullptr; };
    const LockReport mine = FindLockers(held, ProcContextLive());
    Check(mine.error.empty() && find(mine) != nullptr, "Windows reports the process using the file");
    Check(find(mine) && !find(mine)->canEnd && !EndLocker(*find(mine), true).empty(), "a process AnkhCore started is protected");
    Check(find(FindLockers(P(L"lock"), ProcContextLive())) != nullptr, "a folder is checked through its files");

    ProcContext other = ProcContextLive();   // as seen by an unrelated program
    other.selfPid = 0xFFFFFFF0; other.selfNamePrefixes.clear();
    const LockReport r = FindLockers(held, other);
    const LockHolder* h = find(r);
    Check(h && h->canEnd && h->canClose && !h->path.empty() && h->started, "an ordinary program can be ended, with its details shown");
    if (h) {
        Check(!EndLocker(*h, false).empty() && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT, "nothing is ended without a confirmation");
        Check(!AskToClose(*h).empty(), "a program without a window cannot be asked to close, and says so");
        LockHolder reused = *h; reused.started += 1;
        Check(!EndLocker(reused, true).empty() && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT, "a reused process id is never ended");
        Check(EndLocker(*h, true).empty() && WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0, "ending after a confirmation works");
    }
    TerminateProcess(pi.hProcess, 0);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); CloseHandle(ready);
    Check(FindLockers(held, other).holders.empty(), "refresh shows the file is free");
    Check(!FindLockers(P(L"lock\\none"), other).error.empty(), "a missing file is reported");
}

static std::wstring DaclText(const std::wstring& path) { SdHolder h; return h.Load(path) == ERROR_SUCCESS ? SddlOf(h.sd) : std::wstring(); }
static bool SetDacl(const std::wstring& path, const std::wstring& sddl) {
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd, nullptr)) return false;
    const bool ok = SetFileSecurityW(path.c_str(), DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, sd) != 0;
    LocalFree(sd);
    return ok;
}
static void AccessTests() {
    Put(L"acl\\folder\\child.txt", "data"); Put(L"acl\\one.txt", "data");
    std::vector<uint8_t> me = CurrentUserSid();
    LPWSTR sidText = nullptr; ConvertSidToStringSidW(me.data(), &sidText);
    const std::wstring sid = sidText; LocalFree(sidText);
    const std::wstring one = P(L"acl\\one.txt");
    Check(SetDacl(one, L"D:P(A;;FR;;;" + sid + L")"), "test setup: read only");
    AccessInfo i = InspectAccess(one, {});
    Check(i.error.empty() && !i.owner.empty() && i.inheritanceOff && i.entries.size() == 1 && i.entries[0].allow && !i.entries[0].inherited, "inspect: owner and entries");
    Check(i.canRead && !i.canWrite && !i.canModify && !i.fullControl, "inspect: what the user can really do");
    const std::wstring before = DaclText(one);
    Check(!ApplyAccess(one, AccessChange::GrantModify, false, false, P(L"hist"), {}).error.empty() && DaclText(one) == before, "nothing changes without a confirmation");
    const AccessResult g = ApplyAccess(one, AccessChange::GrantModify, false, true, P(L"hist"), {});
    i = InspectAccess(one, {});
    Check(g.error.empty() && g.changed == 1 && g.failed.empty() && i.canModify, "grant modify");
    const RestoreResult back = RestoreAccess(g.backupPath, {});
    Check(back.backupOk && back.restored == 1 && back.failed.empty() && DaclText(one) == before && !InspectAccess(one, {}).canWrite, "rollback restores the exact permissions");
    const AccessResult own = ApplyAccess(one, AccessChange::TakeOwnership, false, true, P(L"hist"), {});
    Check(own.error.empty() && own.failed.empty() && (own.changed + own.unchanged) == 1 && DaclText(one).find(L"FR") != std::wstring::npos, "taking ownership does not touch the permissions");

    const std::wstring child = P(L"acl\\folder\\child.txt");
    SetDacl(child, L"D:P(A;;FR;;;" + sid + L")");
    const std::wstring childBefore = DaclText(child);
    const AccessResult rec = ApplyAccess(P(L"acl\\folder"), AccessChange::GrantFullControl, true, true, P(L"hist"), {});
    Check(rec.error.empty() && rec.failed.empty() && InspectAccess(child, {}).fullControl, "recursive grant reaches the files");
    RestoreAccess(rec.backupPath, {});
    Check(DaclText(child) == childBefore, "recursive rollback");

    // A change to a folder alone is inherited by what is inside; the rollback must take that back too.
    const std::wstring parent = P(L"acl\\parent"), leaf = P(L"acl\\parent\\leaf.txt");
    MakeDirs(parent, nullptr);
    // Files get read access from the folder; the folder alone also allows adding files, so the test can create one that inherits.
    SetDacl(parent, L"D:P(A;OICI;FRFX;;;" + sid + L")(A;CI;0x6;;;" + sid + L")");
    Put(L"acl\\parent\\leaf.txt", "data");
    const std::wstring parentRead = DaclText(parent), leafRead = DaclText(leaf);
    Check(leafRead.find(L";ID;") != std::wstring::npos && !InspectAccess(leaf, {}).canModify, "test setup: the file inherits read access only");
    const AccessResult top = ApplyAccess(parent, AccessChange::GrantModify, false, true, P(L"hist"), {});
    Check(top.error.empty() && InspectAccess(leaf, {}).canModify, "a grant on a folder is inherited by the file inside");
    const RestoreResult undone = RestoreAccess(top.backupPath, {});
    // Windows may add its "auto-inherited" mark to the file; the entries themselves must be exactly the old ones.
    auto entries = [](const std::wstring& s) { const size_t at = s.find(L'(', s.find(L"D:")); return at == std::wstring::npos ? std::wstring() : s.substr(at); };
    Check(undone.failed.empty() && DaclText(parent) == parentRead && entries(DaclText(leaf)) == entries(leafRead) && !InspectAccess(leaf, {}).canModify,
          "folder rollback also takes back what the file inherited");
    SetDacl(parent, L"D:(A;OICI;FA;;;" + sid + L")");
    SetDacl(leaf, L"D:(A;;FA;;;" + sid + L")");

    const ProtectedRoots sys = SystemProtectedRoots();
    Check(!ApplyAccess(WinDir() + L"\\notepad.exe", AccessChange::GrantFullControl, false, true, P(L"hist"), sys).error.empty() &&
          !ApplyAccess(SysDir(), AccessChange::TakeOwnership, true, true, P(L"hist"), sys).error.empty() &&
          !ApplyAccess(P(L"acl").substr(0, 3), AccessChange::GrantFullControl, true, true, P(L"hist"), sys).error.empty(), "Windows folders and whole drives are refused");
    Check(!InspectAccess(WinDir(), sys).changeBlocked.empty(), "inspecting them is allowed and says why changes are blocked");
    SetDacl(one, L"D:(A;;FA;;;" + sid + L")"); SetDacl(child, L"D:(A;;FA;;;" + sid + L")");
}

// A small picture: left half opaque red, right half fully transparent.
static bool MakePicture(const std::wstring& path, UINT w, UINT h, ImgFormat format, USHORT orientation = 0) {
    Com<IWICImagingFactory> f; Com<IWICStream> s; Com<IWICBitmapEncoder> e; Com<IWICBitmapFrameEncode> fr; Com<IPropertyBag2> bag;
    std::vector<BYTE> px(static_cast<size_t>(w) * h * 4, 0);
    for (UINT y = 0; y < h; ++y) for (UINT x = 0; x < w / 2; ++x) { BYTE* p = &px[(static_cast<size_t>(y) * w + x) * 4]; p[2] = 255; p[3] = 255; }
    Com<IWICBitmap> bmp; Com<IWICFormatConverter> conv;
    WICPixelFormatGUID pf = format == ImgFormat::Png ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) || FAILED(f->CreateStream(&s)) ||
        FAILED(s->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) || FAILED(f->CreateEncoder(ImgContainer(format), nullptr, &e)) ||
        FAILED(e->Initialize(s, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&fr, &bag)) || FAILED(fr->Initialize(bag)) || FAILED(fr->SetSize(w, h)) ||
        FAILED(fr->SetPixelFormat(&pf))) return false;
    if (orientation) {
        Com<IWICMetadataQueryWriter> q; PROPVARIANT v; PropVariantInit(&v); v.vt = VT_UI2; v.uiVal = orientation;
        if (FAILED(fr->GetMetadataQueryWriter(&q)) || FAILED(q->SetMetadataByName(L"/app1/ifd/{ushort=274}", &v))) return false;
    }
    return SUCCEEDED(f->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppBGRA, w * 4, static_cast<UINT>(px.size()), px.data(), &bmp)) &&
           SUCCEEDED(f->CreateFormatConverter(&conv)) && SUCCEEDED(conv->Initialize(bmp, pf, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
           SUCCEEDED(fr->WriteSource(conv, nullptr)) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
}
static std::vector<BYTE> PixelAt(const std::wstring& path, UINT x, UINT y) {
    Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; Com<IWICBitmapFrameDecode> fr; Com<IWICFormatConverter> c;
    std::vector<BYTE> px(4, 0);
    WICRect rc{ static_cast<INT>(x), static_cast<INT>(y), 1, 1 };
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) &&
        SUCCEEDED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr)) &&
        SUCCEEDED(f->CreateFormatConverter(&c)) && SUCCEEDED(c->Initialize(fr, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        c->CopyPixels(&rc, 4, 4, px.data());
    return px;
}
static void ImageTests() {
    MakeDirs(P(L"img"), nullptr);
    const std::wstring png = P(L"img\\pic.png");
    Check(MakePicture(png, 40, 20, ImgFormat::Png), "test picture");
    const std::string original = Get(L"img\\pic.png");
    ImgOptions o; o.format = ImgFormat::Jpeg; o.quality = 95;
    const ImgResult j = ConvertImage(png, o);
    Check(j.error.empty() && j.width == 40 && j.height == 20 && NameOf(j.output) == L"pic.jpg", "PNG to JPEG");
    const auto white = PixelAt(j.output, 35, 10), red = PixelAt(j.output, 5, 10);
    Check(white[0] > 240 && white[1] > 240 && white[2] > 240 && red[2] > 230 && red[0] < 30, "transparency becomes white in JPEG");
    const ImgResult j2 = ConvertImage(png, o);
    Check(j2.error.empty() && NameOf(j2.output) == L"pic (2).jpg", "nothing is overwritten");
    o.format = ImgFormat::Tiff; o.maxWidth = 10; o.outputDir = P(L"img\\out");
    const ImgResult t = ConvertImage(png, o);
    Check(t.error.empty() && t.width == 10 && t.height == 5 && PixelAt(t.output, 9, 2)[3] == 0, "resize keeps proportions and transparency");
    UINT w = 0, h = 0; ImgOptions big; big.scalePercent = 300;
    ImgTargetSize(40, 20, big, w, h); Check(w == 40 && h == 20, "no enlarging unless asked");
    big.allowEnlarge = true; ImgTargetSize(40, 20, big, w, h); Check(w == 120 && h == 60, "enlarge when asked");
    o.format = ImgFormat::Bmp; o.maxWidth = 0;
    Check(ConvertImage(png, o).error.empty(), "BMP output");
    Check(Get(L"img\\pic.png") == original, "the original is untouched");
    Put(L"img\\bad.png", "not a picture");
    Check(!ConvertImage(P(L"img\\bad.png"), o).error.empty() && !Has(L"img\\out\\bad.bmp"), "a damaged image fails cleanly");

    const std::wstring turned = P(L"img\\turned.jpg");
    Check(MakePicture(turned, 40, 20, ImgFormat::Jpeg, 6), "test photo with an orientation tag");
    ImgOptions strip; strip.format = ImgFormat::Jpeg;
    const ImgResult s = ConvertImage(turned, strip);
    Check(s.error.empty() && s.width == 20 && s.height == 40 && !s.metadataKept, "removing photo information keeps the photo upright");
    ImgOptions keep = strip; keep.keepMetadata = true;
    const ImgResult k = ConvertImage(turned, keep);
    bool tagKept = false;
    {
        Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; Com<IWICBitmapFrameDecode> fr;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) &&
            SUCCEEDED(f->CreateDecoderFromFilename(k.output.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr)))
            tagKept = ImgOrientation(fr) == 6;
    }
    Check(k.error.empty() && k.metadataKept && k.width == 40 && tagKept, "photo information is kept for JPEG to JPEG");
    keep.format = ImgFormat::Png;
    const ImgResult kp = ConvertImage(turned, keep);
    Check(kp.error.empty() && !kp.metadataKept && !kp.note.empty() && kp.width == 20, "a format change says the information was not kept");
}

static void MetadataTests() {
    const MetaReport pic = InspectFile(P(L"img\\pic.png"), true);
    Check(pic.error.empty() && MetaValue(pic, L"Image data", L"Pixels") && *MetaValue(pic, L"Image data", L"Pixels") == L"40 x 20" && !pic.hasLocation, "picture details");
    Check(MetaValue(pic, L"File", L"SHA-256") && MetaValue(pic, L"File", L"SHA-256")->size() == 64, "file hash");
    const MetaReport exe = InspectFile(SelfPath());
    Check(MetaValue(exe, L"Program", L"Architecture") && *MetaValue(exe, L"Program", L"Architecture") == L"64-bit (x64)", "program architecture");
    Check(MetaValue(exe, L"Program", L"Digital signature") && *MetaValue(exe, L"Program", L"Digital signature") == L"No embedded signature", "an unsigned program is shown as unsigned");
    const MetaReport shell = InspectFile(WinDir() + L"\\explorer.exe");
    Check(MetaValue(shell, L"Program", L"File version") != nullptr && MetaValue(shell, L"Program", L"Product name") != nullptr, "version information");
    Check(!InspectFile(P(L"nothing")).error.empty(), "a missing file is reported");
}

// A minimal stored (uncompressed) ZIP with exactly the given entry name, so a hostile archive can be made.
static std::string RawZip(const std::string& name, const std::string& body) {
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char c : body) { crc ^= c; for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1))); }
    crc = ~crc;
    std::string z;
    auto u16 = [&](uint32_t v) { z += static_cast<char>(v & 255); z += static_cast<char>((v >> 8) & 255); };
    auto u32 = [&](uint32_t v) { u16(v & 65535); u16(v >> 16); };
    const uint32_t n = static_cast<uint32_t>(name.size()), s = static_cast<uint32_t>(body.size());
    u32(0x04034b50); u16(20); u16(0); u16(0); u32(0); u32(crc); u32(s); u32(s); u16(n); u16(0); z += name; z += body;
    const uint32_t central = static_cast<uint32_t>(z.size());
    u32(0x02014b50); u16(20); u16(20); u16(0); u16(0); u32(0); u32(crc); u32(s); u32(s); u16(n); u16(0); u16(0); u16(0); u16(0); u32(0); u32(0); z += name;
    const uint32_t size = static_cast<uint32_t>(z.size()) - central;
    u32(0x06054b50); u16(0); u16(0); u16(1); u16(1); u32(size); u32(central); u16(0);
    return z;
}
static void ArchiveTests() {
    ArcEntry e; e.path = L"folder\\file.txt";
    Check(UnsafeEntryReason(e).empty(), "an ordinary entry is accepted");
    bool all = true;
    for (const wchar_t* bad : { L"..\\evil.txt", L"a/../../evil", L"\\evil", L"/etc/x", L"C:\\Windows\\x", L"file.txt:stream", L"dir\\..  \\x", L"CON", L"" }) { e.path = bad; all = all && !UnsafeEntryReason(e).empty(); }
    Check(all, "hostile entry names are refused");
    ArcEntry dot; dot.path = L".\\sub\\.\\file.txt";
    bool dots = UnsafeEntryReason(dot).empty();
    dot.path = L"."; dot.folder = true; dots = dots && UnsafeEntryReason(dot).empty();
    dot.folder = false; dots = dots && !UnsafeEntryReason(dot).empty();   // a file with no name of its own
    for (const wchar_t* bad : { L".\\..\\evil", L"./../evil", L".\\.. \\x", L"...\\x", L".\\C:\\x" }) { ArcEntry b; b.path = bad; dots = dots && !UnsafeEntryReason(b).empty(); }
    Check(dots, "'./' is accepted; it cannot be used to smuggle in '..'");
    e.path = L"ok"; e.link = true; Check(!UnsafeEntryReason(e).empty(), "links are refused");
    const auto parsed = ParseSevenZipList(L"7-Zip\n\nPath = a.tar\nType = tar\n\n----------\nPath = d\nFolder = +\nSize = 0\n\nPath = d\\l\nSize = 3\nMode = lrwxrwxrwx\n\nPath = s\nSize = 7\nEncrypted = +\nSymbolic Link = x\n");
    Check(parsed.size() == 3 && parsed[0].folder && parsed[1].link && parsed[2].link && parsed[2].encrypted && parsed[2].size == 7, "listing parser");
    Check(QuoteArg(L"a b") == L"\"a b\"" && QuoteArg(L"D:\\") == L"\"D:\\\"", "argument quoting");
    Check(!PasswordProblem(L"p\"w").empty() && PasswordProblem(L"p a& ss\\").empty(), "a password 7-Zip cannot receive is refused");
    Check(ArchiveStem(L"backup.tar.gz") == L"backup" && ArchiveStem(L"x.zip") == L"x" && IsCompressedTar(L"a.TGZ"), "archive names");

    const std::wstring seven = KnownFolder(FOLDERID_ProgramFiles) + L"\\7-Zip\\7z.exe";
    if (!FileExists(seven)) { std::printf("SKIPPED  live archive tests: 7-Zip is not installed\n"); return; }
    const std::wstring arabic = L"\x0635\x0648\x0631\x0629.txt";
    Put(L"arc\\src\\" + arabic, "arabic"); Put(L"arc\\src\\sub\\b.txt", "bee"); Put(L"arc\\src\\with space & (x).txt", "sp");
    const CompressResult c = CreateArchive(seven, { P(L"arc\\src") }, P(L"arc"), L"pack", ArcFormat::Zip);
    Check(c.error.empty() && PathTaken(c.archive), "create a ZIP");
    Check(NameOf(CreateArchive(seven, { P(L"arc\\src") }, P(L"arc"), L"pack", ArcFormat::Zip).archive) == L"pack (2).zip", "an existing archive is never replaced");
    const ArcListing l = ListArchive(seven, c.archive);
    bool hasArabic = false; for (const auto& x : l.entries) hasArabic |= EndsWithI(x.path, arabic);
    Check(l.error.empty() && hasArabic && l.bytes == 11, "Arabic names are listed correctly");
    Check(TestArchive(seven, c.archive).empty(), "integrity check passes");
    const ExtractResult x = ExtractArchive(seven, c.archive, P(L"arc\\out"), true, {});
    Check(x.error.empty() && x.files == 3 && Get(L"arc\\out\\pack\\src\\" + arabic) == "arabic" && Get(L"arc\\out\\pack\\src\\sub\\b.txt") == "bee", "extract into its own folder, Arabic included");
    Put(L"arc\\merge\\src\\sub\\b.txt", "MINE");
    const ExtractResult m = ExtractArchive(seven, c.archive, P(L"arc\\merge"), false, {});
    Check(m.error.empty() && m.files == 3 && m.renamed == 1 && Get(L"arc\\merge\\src\\sub\\b.txt") == "MINE" && Get(L"arc\\merge\\src\\sub\\b (2).txt") == "bee", "merging never overwrites");
    Check(ListDir(P(L"arc\\merge"), true).size() == 1 && ListDir(P(L"arc\\out"), true).size() == 1, "no staging folder is left behind");

    Put(L"arc\\evil.zip", RawZip("../../escaped.txt", "boo"));
    const ExtractResult bad = ExtractArchive(seven, P(L"arc\\evil.zip"), P(L"arc\\victim\\deep"), true, {});
    Check(!bad.error.empty() && !Has(L"arc\\escaped.txt") && !Has(L"arc\\victim\\escaped.txt") && ListDir(P(L"arc\\victim\\deep"), true).empty() && ListDir(P(L"arc\\victim\\deep"), false).empty(),
          "a path traversal archive is refused and writes nothing");
    Put(L"arc\\junk.zip", "this is not an archive");
    Check(!ExtractArchive(seven, P(L"arc\\junk.zip"), P(L"arc\\j"), true, {}).error.empty() && !TestArchive(seven, P(L"arc\\junk.zip")).empty(), "a damaged archive is reported");

    const CompressResult secret = CreateArchive(seven, { P(L"arc\\src") }, P(L"arc"), L"locked", ArcFormat::SevenZ, L"p a& ss\\");
    Check(secret.error.empty(), "create an encrypted 7z");
    const ExtractResult none = ExtractArchive(seven, secret.archive, P(L"arc\\s0"), true, {});
    Check(!none.error.empty() && none.needsPassword, "a missing password is asked for, without hanging");
    Check(!ExtractArchive(seven, secret.archive, P(L"arc\\s1"), true, {}, L"wrong").error.empty() && ListDir(P(L"arc\\s1"), true).empty(), "a wrong password extracts nothing");
    Check(ExtractArchive(seven, secret.archive, P(L"arc\\s2"), true, {}, L"p a& ss\\").error.empty() && Get(L"arc\\s2\\locked\\src\\sub\\b.txt") == "bee", "the right password works");

    const CompressResult tar = CreateArchive(seven, { P(L"arc\\src") }, P(L"arc"), L"bundle", ArcFormat::Tar);
    RunSevenZip(seven, L"a -bd -tgzip -- " + QuoteArg(P(L"arc\\bundle.tar.gz")) + L" " + QuoteArg(tar.archive));
    const ExtractResult tg = ExtractArchive(seven, P(L"arc\\bundle.tar.gz"), P(L"arc\\tg"), true, {});
    Check(tg.error.empty() && tg.files == 3 && Get(L"arc\\tg\\bundle\\src\\sub\\b.txt") == "bee", "tar.gz unpacks in one step");
    ProtectedRoots guard; guard.trees = { P(L"arc\\guarded") };
    Check(!ExtractArchive(seven, c.archive, P(L"arc\\guarded\\in"), true, guard).error.empty() && !Has(L"arc\\guarded"), "protected destinations are refused");
    Check(!CreateArchive(seven, { P(L"arc") }, P(L"arc\\src"), L"loop", ArcFormat::Zip).error.empty(), "an archive cannot contain itself");
    Put(L"arc\\dotevil.zip", RawZip("./../../escaped2.txt", "boo"));
    Check(!ExtractArchive(seven, P(L"arc\\dotevil.zip"), P(L"arc\\victim2\\deep"), true, {}).error.empty() && !Has(L"arc\\escaped2.txt") && !Has(L"arc\\victim2\\escaped2.txt"),
          "a traversal hidden behind './' writes nothing");
    std::atomic<bool> stop{ true };
    Check(!ExtractArchive(seven, c.archive, P(L"arc\\cx"), true, {}, {}, &stop).error.empty() && ListDir(P(L"arc\\cx"), true).empty(), "cancel leaves nothing behind");

    // Names without a stated encoding. "caf<e-acute>": byte 0x82 in the OEM page 437/850, or C3 A9 in UTF-8.
    const std::wstring cafe = L"caf\x00E9.txt";
    Put(L"enc\\oem.zip", RawZip("caf\x82.txt", "oem")); Put(L"enc\\utf8.zip", RawZip("caf\xC3\xA9.txt", "utf")); Put(L"enc\\ascii.zip", RawZip("plain.txt", "p"));
    Check(ZipNameCodePage(P(L"enc\\oem.zip"), 437) == 437 && ZipNameCodePage(P(L"enc\\utf8.zip"), 437) == CP_UTF8 && ZipNameCodePage(P(L"enc\\ascii.zip"), 437) == 0 &&
          ZipNameCodePage(secret.archive, 437) == 0 && ZipNameCodePage(P(L"enc\\missing.zip"), 437) == 0, "the name encoding is read from the archive itself");
    const ExtractResult u8 = ExtractArchive(seven, P(L"enc\\utf8.zip"), P(L"enc\\u"), true, {});
    Check(u8.error.empty() && Get(L"enc\\u\\utf8\\" + cafe) == "utf", "unmarked UTF-8 names come out right");
    if (GetOEMCP() == 437 || GetOEMCP() == 850) {
        const ExtractResult oem = ExtractArchive(seven, P(L"enc\\oem.zip"), P(L"enc\\o"), true, {});
        Check(oem.error.empty() && Get(L"enc\\o\\oem\\" + cafe) == "oem", "unmarked OEM names come out right");
        // The real case: an archive made by Windows' own tar.exe, as 3.0.4's software backup makes them.
        const std::wstring accented = L"caf\x00E9 \x00FC \x00F1.txt";
        Put(L"enc\\tarsrc\\" + accented, "made by tar");
        Run(SysDir() + L"\\tar.exe", L"-a -c -f \"" + P(L"enc\\bytar.zip") + L"\" -C \"" + P(L"enc\\tarsrc") + L"\" .", true, 60000);
        const ArcListing byTar = ListArchive(seven, P(L"enc\\bytar.zip"));
        bool listed = false; for (const auto& x : byTar.entries) listed |= EndsWithI(x.path, accented);
        const ExtractResult tx = ExtractArchive(seven, P(L"enc\\bytar.zip"), P(L"enc\\t"), true, {});
        Check(byTar.error.empty() && listed && tx.error.empty() && Get(L"enc\\t\\bytar\\" + accented) == "made by tar", "a zip made by Windows tar keeps its accented names");
    }
}
