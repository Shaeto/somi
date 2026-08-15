package SOMI::Model::User;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Scopes;
use SOMI::Utils;

use parent 'SOMI::Model::UserProfile';

#### Class Methods ####

# constructor
sub new {
    my $class = shift;
    my $profile = shift // {};
    my $roles = shift // [];
    my $credentials = shift // {};

    my $self = $class->SUPER::new($profile, $roles);

    $self->{ _credentials } = $credentials;

    return $self;
}

sub credentials {
    return shift->{ _credentials };
}

sub access_token {
    return shift->{ _credentials }->{ access_token };
}

sub refresh_token {
    return shift->{ _credentials }->{ refresh_token };
}

1;
__END__

=head1 NAME
SOMI::Model::User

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
