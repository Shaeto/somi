package SOMI::IHE::XDS::Codes;

use strict;
use warnings;

use Exporter 'import';
use XML::LibXML;
use SOMI::Const;

our @EXPORT_OK = (qw(XDS_findEventCode XDS_findTypeCode));

my $IHE_AffinityDomainCodingSpecification;

sub _init {

    #    my $code_filepath = __FILE__;
    #    $code_filepath =~ s/Codes.pm$/codes\/codes.xml/g;
    my $code_filepath = SOMI::Const::SHARE_PATH . '/ihe/codes/codes.xml';

    eval { $IHE_AffinityDomainCodingSpecification = XML::LibXML->load_xml( location => $code_filepath ); };

    #    warn $@ if $@;
}

sub XDS_findEventCode {
    my $code         = shift;
    my $codingScheme = shift;

    return undef unless defined($code);

    return undef unless defined($IHE_AffinityDomainCodingSpecification);

    my $exp = "/Codes/CodeType[\@name=\"eventCodeList\"]/Code[\@code=\"$code\"]"
      . ( defined($codingScheme) ? "[\@codingScheme=\"$codingScheme\"]" : '' );
    my $c = $IHE_AffinityDomainCodingSpecification->findnodes($exp);

    return undef unless defined($c) && $c->size > 0;

    my $n = $c->get_node(1);

    return ( $n->getAttribute('code'), $n->getAttribute('codingScheme'), $n->getAttribute('display') );
}

sub XDS_findTypeCode {
    my $code         = shift;
    my $codingScheme = shift;

    return undef unless defined($code);

    return undef unless defined($IHE_AffinityDomainCodingSpecification);

    my $exp = "/Codes/CodeType[\@name=\"typeCode\"]/Code[\@code=\"$code\"]"
      . ( defined($codingScheme) ? "[\@codingScheme=\"$codingScheme\"]" : '' );
    my $c = $IHE_AffinityDomainCodingSpecification->findnodes($exp);

    return undef unless defined($c) && $c->size > 0;

    my $n = $c->get_node(1);

    return ( $n->getAttribute('code'), $n->getAttribute('codingScheme'), $n->getAttribute('display') );
}

BEGIN {
    __PACKAGE__->_init;
}

1;
__END__

=head1 NAME
SOMI::IHE::XDS::Codes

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
