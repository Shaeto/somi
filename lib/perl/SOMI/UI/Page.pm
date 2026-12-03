package SOMI::UI::Page;

use strict;
use warnings;

use parent 'SOMI::UI::Element';

use SOMI::Untaint;

use Time::HiRes qw();

sub new {
    return shift->SUPER::new(@_);
}

# установка элемента заголовка head, это нужно делать до вызова render
# например head(meta => { 'http-equiv' => 'refresh', content => '10; URL=/' });
sub head {
    my $self    = shift;
    my $element = shift;

    $self->{_dom}->{head}->{$element} = [] unless exists $self->{_dom}->{head}->{$element};

    my $values = ref $_[0] ? $_[0] : {@_};

    my $item = {};

    while ( my ( $name, $value ) = each( %{$values} ) ) {
        if ( ref($value) eq 'ARRAY' ) {
            $item->{$name} = join ';', $value;
        }
        else {
            $item->{$name} = $value;
        }
    }
    push @{ $self->{_dom}->{head}->{$element} }, $item;

    return $self;
}

sub favicon {
    my $self = shift;
    my $path = shift // '';
    my $type = shift;
    return $self->head(link => { 'rel' => 'icon', href => $path, type => (defined($type) ? $type : 'image/x-icon') });
}

sub begin_html {
    my $self = shift;

    return '<html lang="' . $self->lang . '">';
}

# вычисление и заполнение списка идентификаторов требуемых для работы всех элементов ресурсов
sub _assets {
    my $self  = shift;
    my $tree  = shift;
    my $info  = shift;
    my $pri   = shift;
    my $after = shift;

    return undef unless defined($tree) && ref($tree) eq 'HASH';

    my $assets = defined( $tree->{widget} ) ? $tree->{widget}->assets : [];
    for ( my $i = 0 ; $i < scalar(@$assets) ; $i++ ) {
        my $an = $assets->[$i];

        my ( $a, $weight, $module ) = ( $an->{path}, $an->{weight}, $an->{module} );

        if ( exists( $info->{$a} ) ) {
            if ( !exists( $info->{$a}->{widget}->{ $tree->{widget}->id } ) ) {
                $info->{$a}->{widget}->{ $tree->{widget}->id } = 1;
            }
            if ( defined($weight) ) {
                if ( !exists( $info->{$a}->{weight} ) || $weight < $info->{$a}->{weight} ) {
                    $info->{$a}->{weight} = $weight;
                    $pri->{$a} = $weight;
                }
            }
            if ( defined($module) && !exists( $info->{$a}->{module} ) ) {
                $info->{$a}->{module} = $module;
            }
        }
        else {
            $info->{$a} = { widget => { $tree->{widget}->id => 1 } };
            if ( defined($weight) ) {
                $info->{$a}->{weight} = $weight;
                $pri->{$a} = $weight;
            }
            if ( defined($module) ) {
                $info->{$a}->{module} = $module;
            }
        }

        for ( my $j = 0 ; $j < $i ; $j++ ) {
            my $b = $assets->[$j]->{path};
            $after->{$b} = {} unless exists( $after->{$b} );
            $after->{$b}->{$a} = $i + 1;
        }
    }

    foreach my $p ( @{ $tree->{puzzle} } ) {
        if ( ref($p) eq 'HASH' ) {
            $self->_assets( $p, $info, $pri, $after );
        }
    }
    return $self;
}

# проверяет имя запрошенного ресурса в списке известных псевдонимов типа bootstrap, ...
# если находит то возвращает готовый для вставки html код
sub get_predef_asset {
    my $self  = shift;
    my $asset = shift;

    my ($r, @imap);

    if ( $asset eq 'bootstrap' ) {
        $r .= '<link href="' . $self->base_url('/assets/bootstrap/css/bootstrap.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/bootstrap/js/bootstrap.bundle.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'fontawesome' ) {
        $r .= '<link href="' . $self->base_url('/assets/fontawesome/css/fontawesome.min.css') . '" rel="stylesheet" />' . "\n";
    }
    elsif ( $asset eq 'jquery' ) {
        $r .= '<script src="' . $self->base_url('/assets/jquery/jquery.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'jquery-ui' ) {
        $r .= '<link href="' . $self->base_url('/assets/jquery-ui/jquery-ui.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/jquery-ui/jquery-ui.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'datatables' ) {
        $r .= '<link href="' . $self->base_url('/assets/datatables/dataTables.jquery.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/dataTables.min.js') . '"></script>' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/dataTables.jqueryui.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'datatables-select' ) {
        $r .=
          '<link href="' . $self->base_url('/assets/datatables/select/select.jqueryui.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/select/dataTables.select.min.js') . '"></script>' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/select/select.jqueryui.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'datatables-buttons' ) {
        $r .=
          '<link href="' . $self->base_url('/assets/datatables/buttons/buttons.jqueryui.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/buttons/dataTables.buttons.min.js') . '"></script>' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/buttons/buttons.jqueryui.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'datatables-rowReorder' ) {
        $r .=
            '<link href="'
          . $self->base_url('/assets/datatables/rowReorder/rowReorder.jqueryui.min.css')
          . '" rel="stylesheet" />' . "\n";
        $r .=
          '<script src="' . $self->base_url('/assets/datatables/rowReorder/dataTables.rowReorder.min.js') . '"></script>' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/datatables/rowReorder/rowReorder.jqueryui.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'chosen' ) {
        $r .= '<link href="' . $self->base_url('/assets/chosen/chosen.min.css') . '" rel="stylesheet" />' . "\n";
        $r .= '<script src="' . $self->base_url('/assets/chosen/chosen.jquery.min.js') . '"></script>' . "\n";
    }
    elsif ( $asset eq 'bootstrap-icons' ) {
        $r .= '<link href="' . $self->base_url('/assets/bootstrap/icons/bootstrap-icons.min.css') . '" rel="stylesheet" />' . "\n";
    }
    elsif ( $asset eq 'd3' ) {
        $r = '';
        push @imap, [ 'd3', $self->base_url('/assets/d3/d3.min.mjs') ];
    }
    elsif ( $asset eq 'plot' ) {
        $r = '';
        push @imap, [ 'd3', $self->base_url('/assets/d3/d3.min.mjs') ];
        push @imap, [ 'plot', $self->base_url('/assets/plot/plot.min.mjs') ];
    }
    elsif ( $asset eq 'wampy' ) {
        $r = '';
        push @imap, [ 'wampy', $self->base_url('/assets/wampy/wampy.mjs') ];
    }
    elsif ( $asset eq 'marked' ) {
        $r = '';
        push @imap, [ 'marked', $self->base_url('/assets/marked/marked.esm.js') ];
    }

    return ($r, \@imap);
}

# генерация содержимого заголовка HTML для загрузки требуемых ресурсов
sub assets {
    my $self = shift;
    my $tree = shift;

    # тут можно задавать приоритет загрузки ресурсов
    my $asset_priority = { 'jquery' => 10, 'jquery-ui' => 15, 'bootstrap' => 17 };

    my ( $info, $after ) = ( {}, {} );

    $self->_assets( $tree, $info, $asset_priority, $after );

    my $r;

    foreach my $asset ( keys( %{$info} ) ) {
        my $order = 1000 * ( $asset_priority->{$asset} // 100 );

        foreach my $ai ( keys( %{$after} ) ) {
            $order++ if exists( $after->{$ai}->{$asset} );
        }
        $info->{$asset}->{order} = $order;
    }

    my @sorted_assets = sort { $info->{$a}->{order} <=> $info->{$b}->{order} } keys( %{$info} );

    if (0) {
        $r .= '<!--';
        require Data::Dumper;
        $r .= Data::Dumper::Dumper($info) . "\n";
        $r .= Data::Dumper::Dumper($asset_priority) . "\n";
        $r .= Data::Dumper::Dumper($after) . "\n";
        $r .= Data::Dumper::Dumper(@sorted_assets) . "\n";
        $r .= '-->';
    }

    my @importmap = (['#somi/', $self->base_url('/assets/somi/js/')]);

    my $sources = '';

    foreach my $asset (@sorted_assets) {
        my $i  = $info->{$asset};
        my $ri = join( ',', keys( %{ $i->{widget} } ) );

        my ($rr, $imap) = $self->get_predef_asset($asset);
        @importmap = (@importmap, @$imap) if (defined($imap) && scalar(@$imap));

        $sources .= '<!-- +++ ' . $ri . "-->\n";

        if ( defined($rr) ) {
            $sources .= $rr;
        }
        elsif ( $asset =~ /\.css$/ ) {
            $sources .= '<link href="' . $self->base_url($asset) . '" rel="stylesheet" />' . "\n";
        }
        elsif ( $asset =~ /\.js$/ ) {
            $sources .= '<script src="' . $self->base_url($asset) . '"></script>' . "\n";
        }
        elsif ( $asset =~ /\.mjs$/ ) {
            my $path = $self->base_url($asset);
            $sources .= '<script type="module" src="' . $path . '"></script>' . "\n";
            if ( exists( $i->{module} ) ) {
                push @importmap, [ $i->{module}, $path ];
            }
        }
        else {
            $sources .= '<!-- unknown resource "' . $asset . '" -->' . "\n";
        }
        $sources .= '<!-- --- ' . $ri . "-->\n";
    }

    if ( scalar(@importmap) ) {
        $r .= "<script type=\"importmap\">\n{\n\"imports\": {\n";
        for ( my $i = 0 ; $i < scalar(@importmap) ; $i++ ) {
            my $map = $importmap[$i];
            $r .= ( $i ? ',' : '' ) . '"' . $map->[0] . '": "' . $map->[1] . "\"\n";
        }
        $r .= "}\n}\n</script>\n";
    }

    $r .= $sources;

    return $r;
}

# вычисление и заполнение списка SVG требуемых для визуальных элементов
sub _svgs {
    my $self = shift;
    my $tree = shift;
    my $info = shift;

    return undef unless defined($tree) && ref($tree) eq 'HASH';

    my $svgs = defined( $tree->{widget} ) ? $tree->{widget}->svgs : [];
    for ( my $i = 0 ; $i < scalar(@$svgs) ; $i++ ) {
        my $svg = $svgs->[$i];

        $info->{ $svg->{name} } = $svg unless exists( $info->{ $svg->{name} } );
    }

    foreach my $p ( @{ $tree->{puzzle} } ) {
        if ( ref($p) eq 'HASH' ) {
            $self->_svgs( $p, $info );
        }
    }
    return $self;
}

# генерация потока символов SVG указанных в конфигурации всех виджетов
sub svgs {
    my $self = shift;
    my $tree = shift;

    return undef unless defined($tree) && ref($tree) eq 'HASH';

    my $info = {};

    $self->_svgs( $tree, $info );

    my $r     = '';
    my @names = keys %$info;
    if ( scalar(@names) ) {
        $r = '<svg xmlns="http://www.w3.org/2000/svg" class="d-none">' . "\n";
        foreach my $name (@names) {
            my $path = $info->{$name}->{path};

            my $file_path = SOMI::Untaint::untaint_path($self->app->root . $path, $self->app->root);
            if ( defined($file_path) ) {

                # минимально-необходимая реализация алгоритма конвертации стандартного <svg> в <symbol>
                if ( open( my $fh, '<', $file_path ) ) {

                    my $data = '';
                    my $started;
                    while ( my $line = <$fh> ) {
                        chomp $line;
                        if ($started) {
                            $data .= ' ' . $line;
                        }
                        else {
                            my $pos = index( $line, '<svg' );
                            if ( $pos >= 0 ) {
                                $data    = substr( $line, $pos );
                                $started = 1;
                            }
                        }
                    }
                    close($fh);

                    my $pos1 = index( $data, '<svg' );
                    if ( $pos1 >= 0 ) {
                        my $pos2 = index( $data, '>', $pos1 );
                        if ( $pos2 >= 0 ) {
                            my $symbol        = '<symbol';
                            my $svg           = substr( $data, $pos1, $pos2 + 1 );
#                            my @symbol_params = ( 'width', 'height', 'preserveAspectRatio', 'viewBox' );
# сохраняем только viewBox следуя рекомендациям стандарта
                            my @symbol_params = ( 'viewBox' );
                            foreach my $param (@symbol_params) {
                                if ( $svg =~ m/$param\s*=\s*\"([a-zA-Z0-9_\- ]+)\"/ ) {
                                    $symbol .= " $param=\"$1\"";
                                }
                            }
                            $symbol .= " id=\"$name\"";
                            $symbol .= '>';
                            substr( $data, $pos1, $pos2 + 1 ) = $symbol;
                        }
                    }

                    $pos1 = index( $data, '</svg>' );
                    if ( $pos1 >= 0 ) {
                        substr( $data, $pos1, 6 ) = '</symbol>';
                        $r .= $data;
                    }
                }
            }
        }
        $r .= '</svg>' . "\n";
    }

    return $r;
}

sub render {
    my $self    = shift;
    my $wid     = shift;
    my $wparams = shift;

    my $start_time = Time::HiRes::time();

    my $body = $self->SUPER::render( $wid, $wparams );

    return undef unless defined($body);

    my $html = '<!DOCTYPE html>' . "\n";
    $html .= $self->begin_html . "\n";
    $html .= '<head>' . "\n";
    $html .= '<title>' . $self->locale_messages->gettext( $self->title ) . '</title>' . "\n";
    $html .= '<meta charset="UTF-8">' . "\n";
    $html .= '<meta name="viewport" content="width=device-width, initial-scale=1">' . "\n";

    # заполняем head
    while ( my ( $h_name, $h_value ) = each( %{ $self->{_dom}->{head} } ) ) {
        my $s = "<$h_name";
        foreach my $i ( @{$h_value} ) {
            while ( my ( $i_n, $i_v ) = each( %{$i} ) ) {
                $s .= " $i_n=\"$i_v\"";
            }
        }
        $s .= ">";

        $html .= $s . "\n";
    }

    $html .= $self->assets( $self->active_tree ) . "\n";
    $html .= '</head>' . "\n" . $self->svgs( $self->active_tree ) . "\n" . $body;

    my $end_time = Time::HiRes::time();

    $html .=
        '<!-- NS-SOMI Web engine 1.0 ['
      . sprintf( "%0.5fs elapsed", ( $end_time - $start_time ) )
      . '] -->' . "\n";
    $html .= '</html>' . "\n";

    return $html;
}

1;
__END__

=head1 NAME
SOMI::UI::Page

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
