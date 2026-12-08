# Maintainer: Saeed Badreldin <helwanlinux@gmail.com> 
pkgname=hel-prism
pkgver=2.0
pkgrel=1
pkgdesc="A laser and light puzzle game for Helwan Linux"
arch=('x86_64')
url="https://github.com/helwan-linux/hel-prism"
license=('GPL')
depends=('gtk3')
makedepends=('gcc' 'make' 'pkgconf' 'git')
source=("git+https://github.com/helwan-linux/hel-prism.git")
md5sums=('SKIP')

build() {
    cd "$srcdir/hel-prism/helwan-prism"
    make
}

check() {
    cd "$srcdir/hel-prism/helwan-prism"
    make check
}

package() {
    cd "$srcdir/hel-prism/helwan-prism"
    install -Dm755 helwan-prism "$pkgdir/usr/bin/helwan-prism"
    install -Dm644 helwan-prism.desktop "$pkgdir/usr/share/applications/helwan-prism.desktop"
    install -Dm644 icon.png "$pkgdir/usr/share/pixmaps/helwan-prism.png"
    install -d "$pkgdir/usr/share/helwan-prism/levels"
    install -m644 levels/*.lvl "$pkgdir/usr/share/helwan-prism/levels/"
}
