package SOMI::Scope;

use strict;
use warnings;

use feature 'isa';

#### Package Methods ####

#### Class Methods ####

sub new {
    my $class = shift;
    my $scope = shift // '';

    my @path = split( /:/, $scope );

    return undef unless scalar(@path);

    my $self = { _path => \@path };

    bless $self, $class;
    return $self;
}

sub path {
    my $self = shift;

    return $self->{_path};
}

# вычисляет содержит ли данная область в себе проверяемую полностью
# то есть somi:test:data has somi:test а вот somi !has somi:test
sub has {
    my $self  = shift;
    my $scope = shift;

    $scope = SOMI::Scope->new( $scope ) unless $scope isa SOMI::Scope;
    return undef unless defined($scope);

    my $path1 = $self->path;
    my $path2 = $scope->path;

    return 0 if scalar(@$path1) < scalar(@$path2);

    my $i = 0;
    for ( ; $i < scalar(@$path1) && $i < scalar(@$path2) ; $i++ ) {
        return 0 unless ( $path1->[$i] eq $path2->[$i] );
    }

    return $i == scalar(@$path2);
}

# вычисляет содержит ли данная область в себе проверяемую
# пример: somi:data содержит в себе somi:data и somi:data:dicom и somi:data:hl7
# но не содержит somi
sub contains {
    my $self  = shift;
    my $scope = shift;

    $scope = SOMI::Scope->new( $scope ) unless $scope isa SOMI::Scope;
    return undef unless defined($scope);

    my $path1 = $self->path;
    my $path2 = $scope->path;

    return 0 if scalar(@$path1) > scalar(@$path2);

    my $i = 0;
    for ( ; $i < scalar(@$path1) && $i < scalar(@$path2) ; $i++ ) {
        return 0 unless ( $path1->[$i] eq $path2->[$i] );
    }

    return $i == scalar(@$path1);
}

sub stringify {
    my $self = shift;

    return join(':', @{$self->path});
}

1;
__END__

=head1 NAME
SOMI::Scope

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
