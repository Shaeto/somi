package SOMI::Utils;

use strict;
use warnings;

my $NAME = eval { require Sub::Util; Sub::Util->can('set_subname') } || sub { $_[1] };

# snatched from Mojo::Base
sub monkey_patch {
    my ( $class, %patch ) = @_;
    no strict 'refs';
    no warnings 'redefine';
    *{"${class}::$_"} = $NAME->( "${class}::$_", $patch{$_} ) for keys %patch;
}

1;
__END__

=head1 NAME
SOMI::Utils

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
