package SOMI::IHE::XDS::Utils;

use strict;
use warnings;

use Exporter 'import';

our @EXPORT_OK = (
    qw(xds_add_Slots xds_add_LocalizedString xds_add_Classification xds_add_ExternalIdentifier xds_add_objectRef xds_add_Association )
);

my $intid = 1;

sub xds_add_Slots {
    my $doc    = shift;
    my $fields = shift;

    $doc->{Slot} = [] unless exists( $doc->{Slot} );

    while ( my ( $name, $value ) = each %{$fields} ) {
        my @values;

        if ( ref $value eq 'ARRAY' ) {
            foreach ( @{$value} ) {
                push @values, { Value => $_ };
            }
        }
        else {
            push @values, { Value => $value };
        }
        my $s = { name => $name, ValueList => { seq_Value => \@values } };

        push @{ $doc->{Slot} }, $s;
    }
}

sub xds_add_LocalizedString {
    my $doc   = shift;
    my $name  = shift;
    my $value = shift;

    $doc->{$name} = { seq_LocalizedString => [ { LocalizedString => { value => "$value" } } ] };
}

sub xds_add_Classification {
    my $doc = shift;

    # classifiedObject
    my $docid = shift;

    # classificationScheme
    my $class_uid = shift;

    # ValueList
    my $slots = shift;

    # Classification Value
    my $value = shift;

    # displayName
    my $display_name = shift;

    $doc->{Classification} = [] unless exists( $doc->{Classification} );

    my $c = { id => "cid" . $intid++, classifiedObject => $docid, classificationScheme => $class_uid };

    $c->{nodeRepresentation} = $value                    if defined($value);
    xds_add_LocalizedString( $c, "Name", $display_name ) if defined($display_name);

    xds_add_Slots( $c, $slots );

    push @{ $doc->{Classification} }, $c;
}

sub xds_add_ExternalIdentifier {
    my $doc = shift;

    # registryObject
    my $obj_uid = shift;

    # identificationScheme
    my $identificationScheme = shift;

    my $name  = shift;
    my $value = shift;

    $doc->{ExternalIdentifier} = [] unless exists( $doc->{ExternalIdentifier} );

    my $c = { id => "cid" . $intid++, value => $value, registryObject => $obj_uid, identificationScheme => $identificationScheme };

    xds_add_LocalizedString( $c, "Name", $name );

    push @{ $doc->{ExternalIdentifier} }, $c;
}

sub xds_add_Association {
    my $doc = shift;

    my $sourceObjectUid     = shift;
    my $targetObjectUid     = shift;
    my $submissionSetStatus = shift;

    my $c = { id => "cid" . $intid++, sourceObject => $sourceObjectUid, targetObject => $targetObjectUid };

    $c->{associationType} = 'urn:oasis:names:tc:ebxml-regrep:AssociationType:HasMember';

    #    $c->{ associationType } = 'HasMember';

    xds_add_Slots( $c, { SubmissionSetStatus => $submissionSetStatus } );

    $doc->{Association} = $c;
}

sub xds_add_objectRef {
    my $doc     = shift;
    my $ref_uid = shift;

    $doc->{ObjectRef} = [] unless exists( $doc->{ObjectRef} );

    my $c = { id => $ref_uid };

    push @{ $doc->{ObjectRef} }, $c;
}

1;
__END__

=head1 NAME
SOMI::IHE::XDS::Utils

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
