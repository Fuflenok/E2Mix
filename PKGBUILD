# Local package recipe; build from the E2Mix source checkout.
pkgname=e2mix
pkgver=0.30.1
pkgrel=1
pkgdesc='Unofficial TOPPING E2x2 control application'
arch=('x86_64')
url='https://github.com/Fuflenok/E2Mix'
license=('GPL-3.0-only')
depends=('qt6-base' 'hidapi' 'python' 'pipewire' 'wireplumber' 'pipewire-pulse' 'libpulse')
makedepends=('cmake' 'pkgconf')
options=('!debug')
install=e2mix.install
build() {
  cmake -S "$startdir" -B "$srcdir/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
  cmake --build "$srcdir/build" --parallel 2
}
check() {
  QT_QPA_PLATFORM=offscreen ctest --test-dir "$srcdir/build" --output-on-failure
  cd "$startdir"
  python -m unittest test_clock test_mint_profile -q
}
package() {
  DESTDIR="$pkgdir" cmake --install "$srcdir/build"
}
