"""make_release_zip.py - 4.1.0.5 (owner): the download people take from the release page is a ZIP.

Browsers warn hard ("isn't commonly downloaded") about a new, unsigned .exe; a .zip downloads quietly, and the one prompt left is
Windows' own "protected your PC" when the installer is opened, which is a click to accept. The in-app updater is not affected: it
asks GitHub for the exact asset AnkhCore_Installer.exe (eng_appupdate.h), so that file stays on the release next to the ZIP.

Usage: python tools/make_release_zip.py <AnkhCore_Installer.exe> <out folder>
Writes <out>/AnkhCore_Installer.zip (the installer + a short "how to open" note).
"""
import os
import sys
import zipfile

NOTE = (
    "AnkhCore Installer\r\n"
    "\r\n"
    "1. Extract this folder (right-click > Extract All).\r\n"
    "2. Open AnkhCore_Installer.exe.\r\n"
    "3. If Windows shows \"Windows protected your PC\": press More info, then Run anyway.\r\n"
    "   (AnkhCore is new and not yet known to Windows; the installer checks every pack it downloads against AnkhCore's signature.)\r\n"
    "\r\n"
    "١. فك الضغط (كليك يمين > Extract All).\r\n"
    "٢. افتح AnkhCore_Installer.exe.\r\n"
    "٣. لو ظهرت رسالة \"Windows protected your PC\": دوس More info وبعدين Run anyway.\r\n"
)


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    exe, out = sys.argv[1], sys.argv[2]
    if not os.path.isfile(exe):
        print("installer not found:", exe)
        return 1
    os.makedirs(out, exist_ok=True)
    dst = os.path.join(out, "AnkhCore_Installer.zip")
    with zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.write(exe, "AnkhCore_Installer.exe")
        z.writestr("READ ME - how to open.txt", NOTE.encode("utf-8-sig"))
    print("wrote", dst, os.path.getsize(dst), "bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
