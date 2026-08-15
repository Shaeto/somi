use 5.010001;

use ExtUtils::MakeMaker;
use Getopt::Long;

my ( $cxxflags, $current_source_dir, $current_binary_dir, $top_source_dir, $top_binary_dir ) = ( '', '.', '.', '../../..', '../../..' );

GetOptions(
    "current_source_dir=s" => \$current_source_dir,
    "current_binary_dir=s" => \$current_binary_dir,
    "top_source_dir=s"     => \$top_source_dir,
    "top_binary_dir=s"     => \$top_binary_dir,
    "cxxflags=s"           => \$cxxflags
);

my $clang = 0;
for my $a (@ARGV) {
  if ($a =~ /CC=clang/) {
    $clang = 1;
    last;
  }
}

# See lib/ExtUtils/MakeMaker.pm for details of how to influence
# the contents of the Makefile that is written.
WriteMakefile(
    NAME              => 'SOMI::Hash',
    VERSION_FROM      => 'lib/SOMI/Hash.pm', # finds $VERSION
    PREREQ_PM         => {}, # e.g., Module::Name => 1.1
    ($] >= 5.005 ?     ## Add these new keywords supported since 5.005
      (ABSTRACT_FROM  => 'lib/SOMI/Hash.pm', # retrieve abstract from module
       AUTHOR         => 'Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>') : ()),
    LIBS              => ["-L$top_binary_dir/src/crypto -lsomicrypto"], # e.g., '-lm'
    DEFINE            => '-x c++ ' . ($clang ? '-Wno-duplicate-decl-specifier ' : '') . '-DXXH_INLINE_ALL', # e.g., '-DHAVE_SOMETHING'
    INC               => "-std=c++20 $cxxflags -I."
                         . " -I$top_source_dir/include -I$top_source_dir/src/base/include"
                         . " -I$top_source_dir/src/crypto/include -I$top_binary_dir/include",
        # Un-comment this if you add C files to link with later:
    OBJECT            => '$(O_FILES)', # link all the C files too
    XSPROTOARG        => '-prototypes',
    XSOPT             => '-C++ -hiertype',
    TYPEMAPS          => ['perlobject.map'],
    INSTALLDIRS       => 'vendor',
    MAN3PODS          => { },
);

sub MY::postamble
{
	return <<'_EXTRAS_';
fixfiles:
	@dos2unix `cat MANIFEST`
	@$(CHMOD) 644 `cat MANIFEST`
	@$(CHMOD) 755 examples/*.pl

ppport:
	@( cd /tmp; perl -e 'use Devel::PPPort; Devel::PPPort::WriteFile("ppport.h");' )
	@if ! cmp -s ppport.h /tmp/ppport.h; then \
	    ( tkdiff ppport.h /tmp/ppport.h & ); \
	    perl /tmp/ppport.h; \
	fi
_EXTRAS_
}
