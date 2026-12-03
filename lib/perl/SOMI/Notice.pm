package SOMI::Notice;

use strict;
use warnings;

# класс доступа к базе текстовых сообщений

use SOMI::Const;
use SOMI::Utils::File;
use SOMI::Untaint;

#### Package Methods ####

#### Class Methods ####

sub new {
    my $class = shift;

    my $self = {};

    bless $self, $class;
    return $self;
}

# получение текста сообщения по идентификаторам сообщения и языка
sub get {
    my $self      = shift;
    my $notice_id = shift;
    my $lang      = shift // 'en';

    return unless defined($notice_id) && length($notice_id);

    my $file_path;
    if ( $notice_id eq 'login' ) {
        $file_path = SOMI::Untaint::untaint_path( SOMI::Const::CONF_PATH . "/login_notice.${lang}.md", SOMI::Const::CONF_PATH );
        return unless defined($file_path);
        if ( !-f $file_path && $lang ne 'en' ) {
            $file_path = SOMI::Untaint::untaint_path( SOMI::Const::CONF_PATH . "/login_notice.en.md", SOMI::Const::CONF_PATH );
        }
        return unless defined($file_path);
    }
    else {
        $file_path = SOMI::Untaint::untaint_path( SOMI::Const::NOTICE_PATH . "/${notice_id}.${lang}.md", SOMI::Const::NOTICE_PATH );
        return unless defined($file_path);
        if ( !-f $file_path && $lang ne 'en' ) {
            $file_path = SOMI::Untaint::untaint_path( SOMI::Const::NOTICE_PATH . "/${notice_id}.en.md", SOMI::Const::NOTICE_PATH );
        }
        return unless defined($file_path);
    }
    return SOMI::Utils::File::get_text($file_path);
}

1;
__END__

=head1 NAME
SOMI::Notice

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
