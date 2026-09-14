package SOMI::UI::BootstrapPage;

# построитель HTML5 страницы с уклоном в стили Bootstrap

use strict;
use warnings;

use parent 'SOMI::UI::Page';

sub new {
    shift->SUPER::new(@_);
}

# перекрываем базовый метод и задаем нужные нам классы
sub begin_html {
    my $self = shift;

    return '<html lang="' . $self->lang . '" data-bs-theme="auto">';
}

# перекрываем и стилизируем библиотеки
sub get_predef_asset {
    my $self  = shift;
    my $asset = shift;

    my ($r, @imap);

    if ( $asset eq 'datatables' ) {
        $r .= '<link href="' . $self->base_url('/assets/datatables/dataTables.bootstrap5.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/dataTables.min.js') . '"></script>' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/dataTables.bootstrap5.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'datatables-select' ) {
        $r .= '<link href="' . $self->base_url('/assets/datatables/select/select.bootstrap5.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/select/dataTables.select.min.js') . '"></script>' . "\n";
# TODO: устарело ?        $r .= '<script src="' . $self->base_url('/assets/datatables/select/select.bootstrap5.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'datatables-buttons' ) {
        $r .= '<link href="' . $self->base_url('/assets/datatables/buttons/buttons.bootstrap5.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/buttons/dataTables.buttons.min.js') . '"></script>' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/buttons/buttons.bootstrap5.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'datatables-rowReorder' ) {
        $r .= '<link href="' . $self->base_url('/assets/datatables/rowReorder/rowReorder.bootstrap5.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/rowReorder/dataTables.rowReorder.min.js') . '"></script>' . "\n";
# TODO: устарело ?        $r .= '<script src="' . $self->base_url('/assets/datatables/rowReorder/rowReorder.bootstrap5.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'chosen' ) {
        $r .= '<link href="' . $self->base_url('/assets/chosen/bootstrap-chosen.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/chosen/chosen.jquery.min.js') . '"></script>' . "\n";
    } else {
        my $im;
        ($r, $im) = $self->SUPER::get_predef_asset($asset);
        @imap = @$im;
    }

    return ($r, \@imap);
}

1;
__END__

=head1 NAME
SOMI::UI::BootstrapPage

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
