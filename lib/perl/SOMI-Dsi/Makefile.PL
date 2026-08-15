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
    NAME              => 'SOMI::Dsi',
    VERSION_FROM      => 'lib/SOMI/Dsi.pm', # finds $VERSION
    PREREQ_PM         => {}, # e.g., Module::Name => 1.1
    ($] >= 5.005 ?     ## Add these new keywords supported since 5.005
      (ABSTRACT_FROM  => 'lib/SOMI/Dsi.pm', # retrieve abstract from module
       AUTHOR         => 'Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>') : ()),
    LIBS              => [ $SOMI_OTHER_LDFLAGS
                           . ' -Wl,--start-group'
                           . " -L$top_binary_dir/src/dicom -lsomidicom"
                           . " -L$top_binary_dir/src/utils -lsomiutils"
                           . " -L$top_binary_dir/src/base -lsomibase"
                           . ' -luuid'
                           . ' -ldcmdata -loflog -lofstd -lz -lrt'
                           . ' -Wl,--end-group'
                         ],
    DEFINE            => '-x c++ ' . ($clang ? '-Wno-duplicate-decl-specifier ' : '') . '-DHAVE_CONFIG_H -DPTHREADS -D_REENTRANT -D__STDC_FORMAT_MACROS',
    INC               => "-std=c++20 $cxxflags -I. -I$top_source_dir/include -I$top_binary_dir/include"
                         . " -I$top_source_dir/src/utils/include -I$top_source_dir/src/base/include"
                         . " -I$top_source_dir/src/dicom/include -I$top_source_dir/src/net/include",
    OBJECT            => '$(O_FILES)', # link all the C files too
    XSPROTOARG        => '-prototypes',
    XSOPT             => '-C++ -hiertype',
    TYPEMAPS          => ['perlobject.map'],
    INSTALLDIRS       => 'vendor',
    MAN3PODS          => { },
);
