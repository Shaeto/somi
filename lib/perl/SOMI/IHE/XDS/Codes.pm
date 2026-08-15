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
