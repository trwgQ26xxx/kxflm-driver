%global debug_package %{nil}
Name:           kxflm651
Version:        0.1.0
Release:        1%{?dist}
Summary:        CUPS driver for the Panasonic KX-FLM651/653 (GDI/JBIG) and status tool

License:        CC-BY-NC-SA-4.0
URL:            https://creativecommons.org/licenses/by-nc-sa/4.0/
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  pkgconfig(libusb-1.0)
BuildRequires:  cups-devel
BuildRequires:  jbigkit-devel
BuildRequires:  systemd-rpm-macros
Requires:       cups

%description
CUPS filter rastertokxflm (raster -> dither -> JBIG bands -> ESC stream),
the PPD file for the Panasonic KX-FLM651/653 and kxflm-status: reading the
printer status via libusb (alerts, toner, counter, LCD). The filter reports
the printer state (STATE:/ATTR:/INFO:) to CUPS and waits for the print to finish.
The udev rule gives members of group lp and logged-in users access to the status.

%prep
%autosetup

%build
%set_build_flags
%make_build

%install
install -D -m 755 out/rastertokxflm %{buildroot}%{_prefix}/lib/cups/filter/rastertokxflm
install -D -m 644 KX-FLM651.ppd %{buildroot}%{_datadir}/cups/model/panasonic/KX-FLM651.ppd
install -D -m 755 out/kxflm-status %{buildroot}%{_bindir}/kxflm-status
install -D -m 644 data/70-kxflm651.rules %{buildroot}%{_udevrulesdir}/70-kxflm651.rules

%post
%udev_rules_update

%postun
%udev_rules_update

%files
%license LICENSE
%{_prefix}/lib/cups/filter/rastertokxflm
%dir %{_datadir}/cups/model/panasonic
%{_datadir}/cups/model/panasonic/KX-FLM651.ppd
%{_bindir}/kxflm-status
%{_udevrulesdir}/70-kxflm651.rules

%changelog
* Sat Nov 28 2026 trwgQ26xxx <trwgQ26xxx@proton.me> - 0.1.0-1
- First package version: filter, PPD, kxflm-status, udev rule
