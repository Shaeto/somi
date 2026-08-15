use 5.010001;

use ExtUtils::MakeMaker;
use Getopt::Long;

my ( $cxxflags, $current_source_dir, $current_binary_dir, $top_source_dir, $top_binary_dir ) = ( '', '.', '.', '../../..', '../../..' );
my $debug = 0;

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
    NAME              => 'SOMI::Logs::Parser',
    VERSION_FROM      => 'lib/SOMI/Logs/Parser.pm', # finds $VERSION
    PREREQ_PM         => {}, # e.g., Module::Name => 1.1
    ($] >= 5.005 ?     ## Add these new keywords supported since 5.005
      (ABSTRACT_FROM  => 'lib/SOMI/Logs/Parser.pm', # retrieve abstract from module
       AUTHOR         => 'Evgeny Sabelskiy <evgeny.sabelskiy@novoscript.ru>') : ()),
    LIBS              => [$SOMI_OTHER_LDFLAGS . ' -lstdc++ -loficonv'],
    DEFINE            => '-x c++ ' . ($clang ? '-Wno-duplicate-decl-specifier ' : '') . '-DHAVE_CONFIG_H -DPTHREADS -D_REENTRANT -D__STDC_FORMAT_MACROS',
    INC               => "-std=c++20 $cxxflags -I. -I$top_source_dir/include -I$top_binary_dir/include", # e.g., '-I. -I/usr/include/other'
        # Un-comment this if you add C files to link with later:
    OBJECT            => '$(O_FILES)', # link all the C files too
    XSPROTOARG        => '-prototypes',
    XSOPT             => '-C++ -hiertype',
    TYPEMAPS          => ['perlobject.map'],
    OPTIMIZE	      => $debug ? '-g' : '-march=core2 -funroll-loops -O3',
    INSTALLDIRS       => 'vendor',
    MAN3PODS          => { },
);

# Additional 'make' targets
sub MY::postamble
{
    return <<'_EXTRAS_';

ppport:
	@( cd /tmp; perl -e 'use Devel::PPPort; Devel::PPPort::WriteFile("ppport.h");' )
	@if ! cmp -s ppport.h /tmp/ppport.h; then \
	    ( tkdiff ppport.h /tmp/ppport.h & ); \
	    perl /tmp/ppport.h; \
	fi
_EXTRAS_
}

# EOF
