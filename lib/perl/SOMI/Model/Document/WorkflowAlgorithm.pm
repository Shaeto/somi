package SOMI::Model::Document::WorkflowAlgorithm;

use strict;
use warnings;

use parent 'SOMI::Model::Document';

use SOMI::Const;

sub new {
    my $self = shift->SUPER::new(@_);

    $self->{_is_text} = 1;

    $self->content_type('application/json');

    return $self;
}

sub base_urn {
    return SOMI::Const::URN::WORKFLOW_ALGORITHM;
}

sub validate {
    my $self = shift;

    return ( undef, 'Algorithm must be presented as a json document' ) unless $self->content_type eq 'application/json';

    my ( $status, $errstr ) = $self->SUPER::validate(@_);
    return ( $status, $errstr ) unless $status;

    return ( 1, 'OK' );
}

sub create {
    my $self = shift;

    return $self->SUPER::create(SOMI::Const::WORKFLOW_ALGORITHMS_PATH);
}

1;
__END__

=head1 NAME
SOMI::Model::Document::WorkflowAlgorithm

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
