package SOMI::Utils::Validator;
use strict;
use warnings;
use v5.10;

#use HTML::StripTags qw(strip_tags);

use Exporter;

our $VERSION   = '1.00';
our @ISA       = qw(Exporter);
our @EXPORT_OK = qw(validate_htmlinput validate_username validate_userpassword);

sub validate_htmlinput {
    my $value = shift;

    return undef unless $value;

    #    $value = strip_tags($value);

    return $value;
}

sub validate_username {
    my $name = shift;

    return undef unless $name;

    $name =~ s/[\'\"\`\!\@\#\$\%\^\&\*\(\)\/\\\[\]\|\;\:\,\?\<\>\+\=]//g;

    return $name;
}

sub validate_userpassword {
    my $password = shift;

    return undef unless $password;

    return undef
      unless $password =~ m/^[a-zA-Z0-9_\-\!\@\#\$\%\^\&\*\(\)\+\.\<\>\?\{\}\[\]\~]{3,25}$/;

    return $password;
}

1;
__END__

=head1 NAME
SOMI::Utils::Validator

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
