Name:       ngfd-plugin-droid-vibrator
Summary:    Droid Vibrator HAL plugin for ngfd (AIDL IVibrator via libgbinder)
Version:    1.4.2
Release:    1
License:    LGPLv2+
URL:        https://github.com/mer-hybris/ngfd-plugin-droid-vibrator
Source:     %{name}-%{version}.tar.gz
Requires:   ngfd >= 1.0
BuildRequires:  cmake
BuildRequires:  pkgconfig(glib-2.0)
BuildRequires:  pkgconfig(ngf-plugin) >= 1.0
BuildRequires:  pkgconfig(libgbinder)
Conflicts:  ngfd-plugin-native-vibrator

%description
This package contains the Droid Vibrator plugin
for the non-graphical feedback daemon.

%prep
%setup -q -n %{name}-%{version}

%build
%cmake -DNATIVE_VIBRATOR=OFF -DAIDL_VIBRATOR=ON
make %{?_smp_mflags}

%install
rm -rf %{buildroot}
%make_install

%files
%defattr(-,root,root,-)
%license COPYING
%doc README
%{_libdir}/ngf/libngfd_droid-vibrator.so
%{_datadir}/ngfd/plugins.d/50-droid-vibrator.ini
