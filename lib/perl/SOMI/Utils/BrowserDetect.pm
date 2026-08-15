package SOMI::Utils::BrowserDetect;

# based on code from HTTP::BrowserDetect

use strict;
use warnings;

sub new {
    my $class      = shift;
    my $user_agent = shift;

    unless ( defined $user_agent ) {
        $user_agent = $ENV{'HTTP_USER_AGENT'};
    }

    return undef unless defined($user_agent);

    my $self = {
        _user_agent => $user_agent,
        _tests      => { device_tests => {}, browser_tests => {} }
    };

    my $ua = lc $user_agent;

    _test_browser( $self->{_tests}, $ua );
    _test_mobile( $self->{_tests}, $ua );

    bless $self, ref $class || $class;
    return $self;
}

sub mobile {
    my $self = shift;

    return $self->{_tests}->{device_tests}->{mobile};
}

sub _test_browser {
    my $tests = shift;
    my $ua    = shift;

    my $browser_tests = $tests->{browser_tests};

    my $browser        = undef;
    my $browser_string = undef;

    if ( $ua =~ m{(?:edg|edga|edgios)/[\d.]+} ) {
        $browser        = 'edge';
        $browser_string = 'Edge';

        $browser_tests->{edge} = 1;
    }
    elsif ( $ua =~ m{edge/[\d.]+} ) {
        $browser        = 'edge';
        $browser_string = 'Edge';

        $browser_tests->{edgelegacy} = 1;
    }
    elsif (
        $ua =~ m{
                (firebird|iceweasel|phoenix|namoroka|firefox|fxios)
                \/
                ( [^.]* )           # Major version number is everything before first dot
                \.                  # The first dot
                ( [\d]* )           # Minor version number is digits after first dot
            }xo
        && index( $ua, 'not firefox' ) == -1
      )    # Hack for Yahoo Slurp
    {
        # Browser is Firefox, possibly under an alternate name

        $browser        = 'firefox';
        $browser_string = ucfirst( $1 eq 'fxios' ? $browser : $1 );

        $browser_tests->{$1} = 1;
        $browser_tests->{firefox} = 1;
    }
    elsif ( $ua =~ m{opera|opr\/} ) {

        # Browser is Opera

        $browser = 'opera';
        $browser_tests->{opera} = 1;
    }
    elsif ($tests->{trident}
        || index( $ua, 'msie' ) != -1
        || index( $ua, 'microsoft internet explorer' ) != -1 )
    {

        $browser = 'ie';
        $browser_tests->{ie} = 1;

    }
    elsif ( index( $ua, 'samsungbrowser' ) != -1 ) {

        # Has to go above Chrome, it includes 'Chrome/'
        $browser = 'samsung';
        $browser_tests->{$browser} = 1;
    }
    elsif ( index( $ua, 'ucbrowser' ) != -1 ) {

        # Has to go above Safari, Mozilla and Chrome

        $browser = 'ucbrowser';
        $browser_tests->{$browser} = 1;
    }
    elsif (index( $ua, 'chrome/' ) != -1
        || index( $ua, 'crios' ) != -1 )
    {

        # Browser is Chrome

        $browser = 'chrome';
        $browser_tests->{chrome} = 1;

        if ( index( $ua, 'chromium' ) != -1 ) {
            $browser_string = 'Chromium';
        }
    }
    elsif (( index( $ua, 'safari' ) != -1 )
        || ( index( $ua, 'applewebkit' ) != -1 ) )
    {

        # Browser is Safari

        $browser_tests->{safari} = 1;
        $browser = 'safari';
        if (   index( $ua, ' mobile safari/' ) != -1
            || index( $ua, 'mobilesafari' ) != -1 )
        {
            $browser_string = 'Mobile Safari';
            $browser_tests->{mobile_safari} = 1;
        }
        if ( index( $ua, 'puffin' ) != -1 ) {
            $browser_string = 'Puffin';
        }
    }
    elsif (index( $ua, 'mozilla' ) != -1
        && index( $ua, 'compatible' ) == -1 )
    {

        # Browser is a Gecko-powered Netscape (i.e. Mozilla) version

        $browser = 'mozilla';
        if ( index( $ua, 'netscape' ) != -1
            || !$tests->{gecko} )
        {
            $browser = 'netscape';
        }
        elsif ( index( $ua, 'seamonkey' ) != -1 ) {
            $browser = 'seamonkey';
        }
        $browser_tests->{$browser} = 1;
        $browser_tests->{netscape} = 1;
        $browser_tests->{mozilla}  = ( $tests->{gecko} );
    }

    $tests->{browser}        = $browser;
    $tests->{browser_string} = $browser_string;
}

sub _test_mobile {
    my $tests = shift;
    my $ua    = shift;

    my $device_tests  = $tests->{device_tests};
    my $browser_tests = $tests->{browser_tests};

    $device_tests->{mobile} = (
        ( $browser_tests->{firefox} && index( $ua, 'mobile' ) != -1 )
          || ( $browser_tests->{ie}
            && index( $ua, 'windows phone' ) == -1
            && index( $ua, 'arm' ) != -1 )
          || index( $ua, 'windows phone' ) != -1
          || index( $ua, 'up.browser' ) != -1
          || index( $ua, 'nokia' ) != -1
          || index( $ua, 'alcatel' ) != -1
          || index( $ua, 'ericsson' ) != -1
          || index( $ua, 'sie-' ) == 0
          || index( $ua, 'wmlib' ) != -1
          || index( $ua, ' wap' ) != -1
          || index( $ua, 'wap ' ) != -1
          || index( $ua, 'wap/' ) != -1
          || index( $ua, '-wap' ) != -1
          || index( $ua, 'wap-' ) != -1
          || index( $ua, 'wap' ) == 0
          || index( $ua, 'wapper' ) != -1
          || index( $ua, 'blackberry' ) != -1
          || index( $ua, 'mobile' ) != -1
          || index( $ua, 'palm' ) != -1
          || index( $ua, 'smartphone' ) != -1
          || index( $ua, 'windows ce' ) != -1
          || index( $ua, 'palmsource' ) != -1
          || index( $ua, 'iphone' ) != -1
          || index( $ua, 'ipod' ) != -1
          || index( $ua, 'ipad' ) != -1
          || ( index( $ua, 'opera mini' ) != -1
            && index( $ua, 'tablet' ) == -1 )
          || index( $ua, 'htc_' ) != -1
          || index( $ua, 'symbian' ) != -1
          || index( $ua, 'webos' ) != -1
          || index( $ua, 'samsung' ) != -1
          || index( $ua, 'zetor' ) != -1
          || index( $ua, 'android' ) != -1
          || index( $ua, 'symbos' ) != -1
          || index( $ua, 'opera mobi' ) != -1
          || index( $ua, 'fennec' ) != -1
          || $ua =~ m{\bbrew\b}
          || index( $ua, 'obigo' ) != -1
          || index( $ua, 'teleca' ) != -1
          || index( $ua, 'polaris' ) != -1
          || index( $ua, 'opera tablet' ) != -1
          || index( $ua, 'rim tablet' ) != -1
          || ( index( $ua, 'bb10' ) != -1
            && index( $ua, 'mobile' ) != -1 )
          || $device_tests->{psp}
          || $device_tests->{dsi}
          || $device_tests->{'n3ds'}
    );
}

1;
__END__

=head1 NAME
SOMI::Utils::BrowserDetect

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
