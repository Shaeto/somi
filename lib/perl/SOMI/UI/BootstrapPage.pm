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
