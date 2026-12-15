Name:           plasmasaver
Version:        %{plasmasaver_version}
Release:        1%{?dist}
Summary:        SDL3 ribbon screensaver for KDE Plasma 6 on Wayland
License:        LicenseRef-Unknown
URL:            https://github.com/zezba9000/PlasmaSaver
Source0:        %{name}-%{version}.tar.gz
BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  pkgconfig(sdl3) >= 3.2
BuildRequires:  pkgconfig(libsystemd)
BuildRequires:  pkgconfig(wayland-client)
BuildRequires:  pkgconfig(wayland-scanner)
BuildRequires:  pkgconfig(wayland-protocols)
Requires:       systemd

%description
Animated light trails with an optional systemd user service that watches
for idle time and respects Plasma's media and screen lock inhibitors.

%prep
%setup -q

%build
make %{?_smp_mflags} CFLAGS="%{optflags}"

%install
make install DESTDIR="%{buildroot}" libexecdir="%{_libexecdir}"

%check
make check

%files
%{_bindir}/plasmasaver
%{_libexecdir}/plasmasaver-watch
/usr/lib/systemd/user/plasmasaver.service
%{_datadir}/plasmasaver
%doc /usr/share/doc/plasmasaver

%changelog
* Mon Dec 14 2026 PlasmaSaver contributors <zezba9000@users.noreply.github.com> - 0.1.0-1
- Add native packaging for the renderer and idle watcher.
