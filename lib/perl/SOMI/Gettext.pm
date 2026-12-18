package SOMI::Gettext;

use strict;
use warnings;

# упрощеная объектная замена Locale::TextDomain
# предоставляет реализацию getext и ngettext для указанной локали и домена
# в случае отсутствия соответствующего mo файла возвращает исходное сообщение

use Encode                qw(decode);
use File::Spec::Functions qw(catfile);

our (@SYSTEM_LOCALEDIRS);
@SYSTEM_LOCALEDIRS = qw(/usr/share/locale /usr/lib/locale
  /usr/local/share/locale /usr/local/lib/locale);

sub new {
    my ( $class, $locale, $textdomain ) = @_;
    my $self = bless {
        msg       => {},
        plural    => {},
        plural_fn => sub { $_[0] == 1 ? 0 : 1 },
        category  => 'LC_MESSAGES',
        locale    => $locale // '',
    }, $class;
    return $self;
}

sub textdomain {
    my ( $self, $domain ) = @_;

    return $self->{"domain"} if !defined $domain;

    my $mo_file;
    foreach my $localedir (@SYSTEM_LOCALEDIRS) {
        $_ = catfile( $localedir, $self->{'locale'}, $self->{'category'}, "$domain.mo" );
        if ( -f $_ && -r $_ ) {
            $mo_file = $_;
            last;
        }
    }

    if ( defined $mo_file ) {
        my ( $ok, $err ) = $self->load($mo_file);
        return ( undef, $err ) unless $ok;
    }

    return $self;
}

sub load {
    my ( $self, $mo_file ) = @_;

    open my $fh, '<:raw', $mo_file or return ( undef, "Cannot open $mo_file: $!" );
    local $/;
    my $buf = <$fh>;
    close $fh;

    my $buf_len = defined($buf) ? length($buf) : 0;
    return ( undef, "Invalid .mo file (too short): $mo_file" ) if $buf_len < 28;

    my $magic = unpack( 'N', substr( $buf, 0, 4 ) );
    my $fmt;
    if ( $magic == 0xde120495 ) {
        $fmt = 'V';    # little-endian
    }
    elsif ( $magic == 0x950412de ) {
        $fmt = 'N';    # big-endian
    }
    else {
        return ( undef, "Invalid .mo magic number in $mo_file" );
    }

    my ( $rev, $count, $orig_off, $trans_off ) = unpack( "${fmt}4", substr( $buf, 4, 16 ) );
    my $tab_bytes = $count * 8;

    if ( $orig_off + $tab_bytes > $buf_len || $trans_off + $tab_bytes > $buf_len ) {
        return ( undef, "Corrupted .mo header offsets in $mo_file" );
    }

    my @orig_tab  = unpack( "${fmt}" . ( $count * 2 ), substr( $buf, $orig_off,  $tab_bytes ) );
    my @trans_tab = unpack( "${fmt}" . ( $count * 2 ), substr( $buf, $trans_off, $tab_bytes ) );

    for ( my $i = 0 ; $i < $count * 2 ; $i += 2 ) {
        my ( $k_len, $k_off ) = @orig_tab[ $i, $i + 1 ];
        my ( $v_len, $v_off ) = @trans_tab[ $i, $i + 1 ];

        if ( $k_off + $k_len > $buf_len || $v_off + $v_len > $buf_len ) {
            return ( undef, "Corrupted string entry in $mo_file" );
        }

        my $raw_k = substr( $buf, $k_off, $k_len );
        my $raw_v = substr( $buf, $v_off, $v_len );

        if ( $raw_k eq '' ) {
            $self->{plural_fn} = _compile_plural($raw_v);
            next;
        }

        my $dk = decode( 'UTF-8', $raw_k );
        my $dv = decode( 'UTF-8', $raw_v );

        if ( index( $dk, "\0" ) != -1 ) {
            my ($id)  = split /\0/, $dk, 2;
            my @forms = split /\0/, $dv;
            $self->{plural}{$id} = \@forms;
            $self->{msg}{$id}    = $forms[0];
        }
        else {
            $self->{msg}{$dk} = $dv;
        }
    }

    return $self;
}

sub gettext {
    my ( $self, $id ) = @_;
    return $self->{msg}{$id} // $id;
}

sub ngettext {
    my ( $self, $id, $id_plural, $n ) = @_;
    my $forms = $self->{plural}{$id};
    return ( $n == 1 ? $id : $id_plural ) unless $forms;

    my $idx = $self->{plural_fn}->($n);
    return $forms->[$idx] // $forms->[0];
}

sub _compile_plural {
    my ($header) = @_;
    if ( $header =~ /Plural-Forms:\s*nplurals=\d+;\s*plural=([^;\r\n]+)/i ) {
        my $expr = $1;
        if ( $expr =~ m{\A[n0-9\s%!=<>?:&|()+\-*/]+\z} ) {
            $expr =~ s/\bn\b/\$n/g;
            my $fn = eval "sub { my \$n = shift; return int($expr); }";
            return $fn if ref $fn eq 'CODE';
        }
    }
    return sub { $_[0] == 1 ? 0 : 1 };
}

1;
__END__

=head1 NAME
SOMI::Gettext

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

SPDX-License-Identifier: AGPL-3.0-or-later

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as
published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see L<https://gnu.org>.

=cut
