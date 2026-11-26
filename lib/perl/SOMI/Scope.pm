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

# перегружаем базовый оператор сравнения
use overload
  'cmp'    => \&cmp,
  fallback => 1;

# сравнивает два scope поэлементно лексикографически
sub cmp {
    my ( $self, $other, $swap ) = @_;

    my ( $p1, $p2 ) = ( $self->path, $other->path );
    ( $p1, $p2 ) = ( $p2, $p1 ) if $swap;

    my $min_len = @$p1 < @$p2 ? @$p1 : @$p2;

    for my $i ( 0 .. $min_len - 1 ) {
        my $res = $p1->[$i] cmp $p2->[$i];
        return $res if $res;
    }

    return @$p1 <=> @$p2;
}

# вычисляет содержит ли данная область в себе проверяемую полностью
# то есть somi:test:data has somi:test а вот somi !has somi:test
sub has {
    my $self  = shift;
    my $scope = shift;

    $scope = SOMI::Scope->new($scope) unless $scope isa SOMI::Scope;
    return undef                      unless defined($scope);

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

    $scope = SOMI::Scope->new($scope) unless $scope isa SOMI::Scope;
    return undef                      unless defined($scope);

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

    return join( ':', @{ $self->path } );
}

1;
__END__

=head1 NAME
SOMI::Scope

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
