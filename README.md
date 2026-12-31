# Panasonic KX-FLM651 / KX-FLM653 USB Driver

Open-source CUPS driver for the **Panasonic KX-FLM651 / KX-FLM653** (GDI printer, JBIG-compressed ESC stream, USB `04da:0f03`).

[![Panasonic KX-FLM653](PHOTOS/KX_FLM653.JPG)](PHOTOS/KX_FLM653.JPG)

## Components

| Component | Description |
|---|---|
| `rastertokxflm` | CUPS filter: CUPS raster → dithering → 512-line JBIG bands → printer ESC stream. Also reports printer state to CUPS (`STATE:`, `ATTR: marker-levels`, `INFO:`). |
| `KX-FLM651.ppd` | PPD: paper size, 300/600 dpi, media type, Toner Saving. |
| `kxflm-status` | Printer status tool (libusb): state, alerts, toner, page counter, LCD. Supports `-j` (JSON), `-w <sec>` (watch), `--hex <record>` (offline decoding). |
| `data/70-kxflm651.rules` | udev rule giving the logged-in user access to the printer. |
| `tests/mkraster` | Test tool: PGM → CUPS raster. |

## Features

- Paper: A4, Letter, Legal, Envelope #10, Envelope DL
- Resolution: 600 and 300 dpi
- Media types: plain, transparency, envelope, thick, labels
- Toner Saving (off by default)
- Copies, grayscale printing
- Job and printer-state monitoring in CUPS (jam, cover open, out of paper, toner)

Not supported: scanner, fax, duplex.

## Build

Requirements: `gcc make cups-devel jbigkit-devel libusb1-devel pkgconf-pkg-config`
(Debian/Ubuntu: `gcc make libcups2-dev libjbig-dev libusb-1.0-0-dev pkg-config`).

```bash
cd DRIVER
make                     # binaries and objects go to DRIVER/out/
make rpm                 # RPM: DRIVER/out/kxflm651-<version>-1.<dist>.<arch>.rpm (also needs rpm-build)
```

## Install / uninstall (RPM)

```bash
sudo dnf install ./out/kxflm651-0.1.0-1.*.x86_64.rpm
sudo dnf remove kxflm651
```

The package installs the filter to `/usr/lib/cups/filter/`, the PPD to `/usr/share/cups/model/panasonic/`,
`kxflm-status` to `/usr/bin/` and the udev rule. Then add the printer (USB, KX-FLM651 driver) in the CUPS
settings. Remove the printer queue yourself if you no longer need it (`lpadmin -x KX-FLM651`).

## Install / uninstall (Debian/Ubuntu)

```bash
sudo apt install build-essential debhelper dpkg-dev libcups2-dev libjbig-dev libusb-1.0-0-dev pkg-config
cd DRIVER
make deb                 # DRIVER/out/kxflm651_<version>-1_<arch>.deb
sudo apt install ./out/kxflm651_0.1.0-1_*.deb
sudo apt remove kxflm651
```

`make install [DESTDIR=... prefix=/usr]` installs the files directly (used by both the RPM and the DEB build).

## Usage

```bash
kxflm-status             # printer status
kxflm-status -j          # JSON
lp -d KX-FLM651 file.pdf
lp -d KX-FLM651 -o TonerSave=True file.pdf
```

## Tests

`make test` runs the tests from `DRIVER/tests/` (not kept in the repository; skipped when the directory is missing).
They need `python3`, Pillow and `pbmtojbg` (Fedora: `netpbm-progs` provides `pnmtojbig`, symlink it as `pbmtojbg`).

## License

Shield: [![CC BY-NC-SA 4.0][cc-by-nc-sa-shield]][cc-by-nc-sa]

This work is licensed under a
[Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License][cc-by-nc-sa].

[![CC BY-NC-SA 4.0][cc-by-nc-sa-image]][cc-by-nc-sa]

[cc-by-nc-sa]: http://creativecommons.org/licenses/by-nc-sa/4.0/
[cc-by-nc-sa-image]: https://licensebuttons.net/l/by-nc-sa/4.0/88x31.png
[cc-by-nc-sa-shield]: https://img.shields.io/badge/License-CC%20BY--NC--SA%204.0-lightgrey.svg
