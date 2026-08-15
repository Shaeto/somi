use 5.010001;

use ExtUtils::MakeMaker;
use Getopt::Long;

# $ExtUtils::MakeMaker::Verbose = 1;

my ( $cxxflags, $current_source_dir, $current_binary_dir, $top_source_dir, $top_binary_dir ) = ( '', '.', '.', '../../..', '../../..' );

GetOptions(
    "current_source_dir=s" => \$current_source_dir,
    "current_binary_dir=s" => \$current_binary_dir,
    "top_source_dir=s"     => \$top_source_dir,
    "top_binary_dir=s"     => \$top_binary_dir,
    "cxxflags=s"           => \$cxxflags
);

if ( ! -e 'ppport.h' ) {
    require Devel::PPPort;
    Devel::PPPort::WriteFile();
}

if ( ! -e 'ipcevent.cpp' ) {
    symlink("$top_source_dir/src/ipcevent.cpp", 'ipcevent.cpp');
}

if ( ! -e 'ipcclient.cpp' ) {
    symlink("$top_source_dir/src/ipcclient.cpp", 'ipcclient.cpp');
}

if ( ! -e 'socket.cpp' ) {
    symlink("$top_source_dir/src/socket.cpp", 'socket.cpp');
}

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
    NAME              => 'SOMI::IPC',
    VERSION_FROM      => 'lib/SOMI/IPC.pm', # finds $VERSION
    PREREQ_PM         => {}, # e.g., Module::Name => 1.1
    ($] >= 5.005 ?     ## Add these new keywords supported since 5.005
      (ABSTRACT_FROM  => 'lib/SOMI/IPC.pm', # retrieve abstract from module
       AUTHOR         => 'Evgeny Sabelskiy <evgeny.sabelskiy@novoscript.ru>') : ()),
    LIBS              => ["-luuid -lstdc++"
                          . " -L$top_binary_dir/src/utils -lsomiutils"
                          . " -L$top_binary_dir/src/xmlcpp -lxmlcpp -lxml2"
#                          . " -L$top_binary_dir/src/crypto -lcrypto -lxmlcpp -lxml2"
                         ],
    DEFINE            => '-x c++ ' . ($clang ? '-Wno-duplicate-decl-specifier ' : ''), # e.g., '-DHAVE_SOMETHING'
    INC               => "-std=c++20 $cxxflags -I. -I$top_source_dir/include"
                         . " -I$top_source_dir/src/xmlcpp/include -I$top_source_dir/src/utils/include"
                         . " -I$top_binary_dir/include -I$top_source_dir/src/base/include -I$top_source_dir/src/crypto/include",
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
