package SOMI::CLI;

use strict;
use warnings;

use parent 'SOMI::Base';

use Mojo::Loader qw(find_modules data_section load_class);
use Term::ReadLine;
use POSIX;    #  for sigaction below
use Encode qw(encode decode_utf8);
use JSON;

use SOMI::Const;
use SOMI::Model::Router;
use SOMI::Model::Storages;
use SOMI::Utils::Units;
use SOMI::Utils::File;
use SOMI::CLI::Parser;

use URI::Escape;
use DateTime;

#### Class Methods ####

sub new {
    my $self = shift->SUPER::new( @_, logpath => SOMI::Const::CLI_LOG_FILE, loglevel => 'debug' );

    my $params = shift // {};

    @{$self}{ keys %$_ } = values %$_ for {
        _is_interactive => 0,
        _term         => undef,
        _path         => SOMI::Const::SHARE_PATH . '/cli',
        _title        => exists( $params->{title} ) ? $params->{title} : 'somi@',
        _cli_path     => [],
        _PS1          => '\w[\!]$ ',
        _PS2          => '> ',
        _HISTFILE     => ( $ENV{HOME} || ( ( getpwuid($<) )[7] ) ) . "/.somicli_history",
        _HISTSIZE     => 256,
        _INPUTRC      => ( $ENV{HOME} || ( ( getpwuid($<) )[7] ) ) . "/.somiclirc"
    };

    $self->{_ARGV} = $params->{ARGV} if ( exists( $params->{ARGV} ) );

    return $self;
}

sub init {
    my $self = shift;

    my $menu = {};

    for my $module ( find_modules 'SOMI::CLI::Module' ) {
        my $e = load_class $module;
        warn qq{Loading "$module" failed: $e} and next if ref $e;
        _add_menu( $module, $menu, $module->getlex($self) );
    }

    $self->{_menu} = $menu;

    return 1;
}

sub _add_menu {
    my $module   = shift;
    my $commands = shift;
    my $reginfo  = shift;

    if ( ref($reginfo) ne 'ARRAY' ) {
        warn $module . "\:\:\$lex must be ARRAY!";
        return;
    }

    if ( scalar( @{$reginfo} ) % 2 != 0 ) {
        warn $module . "\:\:\$lex array size must be even!";
        return;
    }

    for ( my $i = 0 ; $i < scalar( @{$reginfo} ) ; $i += 2 ) {
        my $name = $reginfo->[$i];
        my $node = $reginfo->[ $i + 1 ];

        if ( ref($name) ) {
            warn "$module: wrong node name at position $i";
            next;
        }

        if ( ref($node) eq 'HASH' ) {

            # command
            if ( exists( $commands->{$name} ) ) {
                warn "$module: lex #$i, command $name is already allocated";
                next;
            }

            # copy ref to command definition to main menu
            $commands->{$name} = { command => $node };
        }
        elsif ( ref($node) eq 'ARRAY' ) {

            # node
            if ( exists( $commands->{$name} ) ) {
                if ( !exists( $commands->{$name}->{node} ) ) {
                    warn "$module: lex #$i, node $name is already allocated";
                    next;
                }
            }
            else {
                $commands->{$name} = { node => {} };
            }
            _add_menu( $module, $commands->{$name}->{node}, $node );
        }
        else {
            warn "$module: lex #$i, element $name ($module) has invalid type of node";
            next;
        }
    }
}

# чтение SOMI openapi для свойств
sub _somi_schema {
    my $self = shift;

    return $self->{_schema} if exists( $self->{_schema} ) && defined( $self->{_schema} );

    my $schema_data = SOMI::Utils::File::get_text( SOMI::Const::SHARE_PATH . "/openapi/properties/openapi.json" );
    return undef unless defined($schema_data);

    my $json_engine = JSON->new->utf8;
    my $schema;

    eval { $schema = $json_engine->decode($schema_data); };
    return undef if ($@);

    $self->{_schema} = $schema;
    return $schema;
}

sub _get_ref {
    my $self    = shift;
    my $openapi = shift;
    my $ref     = shift;

    my @refa = split( '/', $ref );
    return undef unless scalar(@refa) > 1 && $refa[0] eq '#';

    my $refn = $openapi;
    for ( my $i = 1 ; $i < scalar(@refa) ; $i++ ) {
        $refn = $refn->{ $refa[$i] };
        return undef unless defined($refn);
    }

    return $refn;
}

sub _resolve_schema {
    my $self    = shift;
    my $openapi = shift;
    my $schema  = shift;

    if ( ref($schema) eq 'HASH' ) {
        my $ref = $schema->{'$ref'};
        $schema = $self->_resolve_schema( $openapi, $self->_get_ref( $openapi, $ref ) ) if defined($ref);
        foreach my $n ( keys %$schema ) {
            $schema->{$n} = $self->_resolve_schema( $openapi, $schema->{$n} );
        }
    }
    elsif ( ref($schema) eq 'ARRAY' ) {
        for ( my $i = 0 ; $i < scalar(@$schema) ; $i++ ) {
            $schema->[$i] = $self->_resolve_schema( $openapi, $schema->[$i] );
        }
    }

    # некоторые частные случаи
    my $allOf;
    $allOf = $schema->{allOf} if ref($schema) eq 'HASH';
    if ( defined($allOf) && ref($allOf) eq 'ARRAY' && scalar(@$allOf) ) {
        my $is_ok  = 0;
        my $object = { type => 'object', properties => {} };
        $is_ok = 1;
        for ( my $i = 0 ; $i < scalar(@$allOf) ; $i++ ) {
            my $obj = $allOf->[$i];

            # удаляем пустые описания, возможно это неразрешенные внешние ссылки
            next if !%$obj;
            if ( ref($obj) ne 'HASH' || $obj->{type} ne 'object' ) {
                $is_ok = 0;
                last;
            }
            while ( my ( $pname, $pvalue ) = each %{ $obj->{properties} } ) {
                $object->{properties}->{$pname} = $pvalue;
            }
        }
        $schema = $object if $is_ok;
    }

    return $schema;
}

sub _get_cmd_req_schema {
    my $self       = shift;
    my $openapi    = shift;
    my $cmd_schema = shift;

    return undef unless exists( $cmd_schema->{requestBody}->{content}->{'application/json'}->{schema} );

    my $req_body_schema = $self->_resolve_schema( $openapi, $cmd_schema->{requestBody}->{content}->{'application/json'}->{schema} );

    return $req_body_schema;
}

sub _get_cmd_rsp_schema {
    my $self       = shift;
    my $openapi    = shift;
    my $cmd_schema = shift;

    return undef unless exists( $cmd_schema->{responses}->{200}->{content}->{'application/json'}->{schema} );

    my $rsp_body_schema =
      $self->_resolve_schema( $openapi, $cmd_schema->{responses}->{200}->{content}->{'application/json'}->{schema} );

    return $rsp_body_schema;
}

# превращает openapi схему запроса в описание параметров команды CLI
sub _cmd_props_to_defs {
    my $self       = shift;
    my $properties = shift;

    my $defs = {};

    while ( my ( $propname, $propval ) = each %$properties ) {
        my $type     = $propval->{type}      // '';
        my $units    = $propval->{'x-units'} // '';
        my $format   = $propval->{'format'}  // '';
        my $prop     = {};
        my $is_array = 0;

        $prop->{'-type'} = $type;

        if ( $type eq 'array' ) {
            $type     = $propval->{items}->{type} // '';
            $is_array = 1;
        }

        if ( $type eq 'string' ) {
            if ( exists( $propval->{'enum'} ) ) {
                $prop = $propval->{'enum'};
            }
            elsif ( $units eq 'bytes' ) {
                $prop->{'-format'} = 'bytes';
            }
        }
        elsif ( $type eq 'integer' ) {
            if ( $format eq 'time-stamp' ) {
                $prop->{'-format'} = 'time-stamp';
            }
            elsif ( $units eq 'seconds' ) {
                $prop->{'-format'} = 'duration';
            }
            elsif ( $units eq 'bytes' ) {
                $prop->{'-format'} = 'bytes';
            }
        }
        elsif ( $type eq 'object' ) {
            $prop->{'-format'} = 'variable';
        }
        $defs->{$propname} = $prop;
    }
    return $defs;
}

sub _remove_entries {
    my $path   = shift;
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return ( 0, undef );
    }

    my $ids = $cli->get_param_ids( $params, $defs );
    if ( !defined($ids) || scalar(@$ids) == 0 ) {
        $cli->error('no record IDs provided');
        return ( 0, undef );
    }

    foreach my $id (@$ids) {
        my ( $c_id, $cond ) = $config->delete_record( $path, $id );
        if ( !defined($c_id) ) {
            $cli->error("failed to remove record $id from $path: $cond");
            return ( 0, undef );
        }
    }

    return ( 1, "" );
}

sub _set_entry {
    my $path   = shift;
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return ( 0, undef );
    }

    my $ids = $cli->get_param_ids( $params, $defs );
    if ( !defined($ids) || scalar(@$ids) == 0 ) {
        $cli->error('no record IDs provided');
        return ( 0, undef );
    }

    my ( $new_entry, $entry, $cond );

    ( $entry, $cond ) = $cli->get_param_entry( $params, $defs );
    if ( !defined($entry) ) {
        $cli->error("no record: $cond");
        return ( 0, undef );
    }

    foreach my $id (@$ids) {
        ( $new_entry, $cond ) = $config->set_record( $path, $id, $entry );
        if ( !defined($new_entry) ) {
            $cli->error("failed to change record $id from $path: $cond");
            return ( 0, undef );
        }
    }
    return ( 1, '' );
}

sub _add_entry {
    my $path   = shift;
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return ( 0, undef );
    }

    my ( $new_entry, $entry, $cond );

    ( $entry, $cond ) = $cli->get_param_entry( $params, $defs );
    if ( !defined($entry) ) {
        $cli->error("no record: $cond");
        return ( 0, undef );
    }

    ( $new_entry, $cond ) = $config->add_record( $path, $entry );
    if ( !defined($new_entry) ) {
        $cli->error("failed to add record for $path: $cond");
        return ( 0, undef );
    }

    return ( 1, [ $new_entry->{id} ] );
}

sub _print_entries {
    my $path   = shift;
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return ( 0, undef );
    }

    my ( $table, $cond ) = ( [], undef );
    my $ids = $cli->get_param_ids( $params, $defs );
    if ( defined($ids) ) {
        foreach my $id (@$ids) {

            # load one record by id
            my ( $entry, $cond ) = $config->get_record( $path, $id, 1 );
            if ( defined($entry) ) {
                push @$table, $entry;
            }
            else {
                $cli->warn("failed to load entry $id for $path: $cond") unless defined($entry);
                return ( 0, undef );
            }
        }

        return ( 1, undef ) unless scalar(@$table);
    }
    else {

        # load all entries of the table
        ( $table, $cond ) = $config->get_table($path);
        if ( !defined($table) ) {
            $cli->error("failed to load list of entries for $path: $cond") unless defined($table);
            return ( 0, undef );
        }
    }

    my $fields = $params->{fields};
    if ( defined($fields) && ref($fields) eq 'ARRAY' ) {
        if ( scalar(@$fields) == 1 ) {
            my $s = '';
            foreach my $entry (@$table) {
                $s .= ( $entry->{value}->{ $fields->[0] } // '' ) . "\n";
            }
            return ( 1, $s );
        }
    }

    return ( 1, $cli->print_table( $table, $defs ) );
}

sub _find_entries {
    my $path   = shift;
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return ( 0, undef );
    }

    my $ids = $cli->get_param_ids( $params, $defs );
    if ( defined($ids) && scalar(@$ids) ) {
        return ( 1, $ids );
    }

    # load all entries of the table
    my ( $table, $cond ) = $config->get_table($path);
    if ( !defined($table) ) {
        $cli->error("failed to load list of entries for $path: $cond") unless defined($table);
        return ( 0, undef );
    }

    my $match_entry;
    ( $match_entry, $cond ) = $cli->get_param_entry( $params, $defs );
    if ( !defined($match_entry) ) {
        $cli->error("no record: $cond");
        return ( 0, undef );
    }

    $ids = [];
    foreach my $entry (@$table) {
        my $match = 1;
        foreach my $pname ( keys %$match_entry ) {
            if ( $entry->{value}->{$pname} ne $match_entry->{$pname} ) {
                $match = 0;
                last;
            }
        }
        push( @$ids, $entry->{id} ) if $match;
    }

    return ( 0, undef ) if scalar(@$ids) == 0;
    return ( 1, $ids );
}

sub _print_scalar {
    my $path   = shift;
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return ( 0, undef );
    }

    # читаем содержимое скаляра
    my ( $scalar, $cond ) = $config->get_scalar($path);

    if ( !defined($scalar) ) {
        $cli->error("failed to read scalar for $path: $cond") unless defined($scalar);
        return ( 0, undef );
    }

    return ( 1, $cli->print_scalar( $scalar, $defs ) );
}

sub _set_scalar {
    my $path   = shift;
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return ( 0, undef );
    }

    my ( $new_value, $entry, $cond );

    ( $entry, $cond ) = $cli->get_param_entry( $params, $defs );
    if ( !defined($entry) ) {
        $cli->error("no parameters: $cond");
        return ( 0, undef );
    }

    my $value = $entry->{value};
    if ( !defined($value) ) {
        $cli->error('no scalar value provided');
        return ( 0, undef );
    }

    ( $new_value, $cond ) = $config->set_scalar( $path, $value );
    if ( !defined($new_value) ) {
        $cli->error("failed to change scalar $path: $cond");
        return ( 0, undef );
    }
    return ( 1, "" );
}

# список имён всех скалярных величин свойств конфигурации SOMI
sub scalars_list {
    my $self = shift;

    my $schema = $self->_somi_schema();
    my @names =
      sort { $a cmp $b } grep { $_ =~ /^\w+$/ && $_ !~ /Table(?=$|[:\/])/ } map { substr( $_, 1 ) } keys %{ $schema->{paths} };
    return \@names;
}

# список имён всех табличных величин свойств конфигурации SOMI
sub tables_list {
    my $self = shift;

    my $schema = $self->_somi_schema();
    my @names  = sort { $a cmp $b } grep { $_ =~ /^\w+$/ && $_ =~ /Table$/ } map { substr( $_, 1 ) } keys %{ $schema->{paths} };
    return \@names;
}

# собираем данные о существующих пунктах меню
sub _menu_cmd_exists {
    my $menu = shift;

    my $h = {};

    return $h if !defined($menu) || ref($menu) ne 'ARRAY';

    for ( my $i = 0 ; $i < scalar(@$menu) ; $i += 2 ) {
        $h->{ $menu->[$i] } = $menu->[ $i + 1 ];
    }
    return $h;
}

# импортирует данные о ресурсе из SOMI OpenAPI схемы и создаёт описание меню
sub make_menu {
    my $self = shift;

    # путь до ресурса зарегистрированный в openapi
    my $path = shift;

    # ссылка на структуру принимающую элементы меню
    my $dest = shift;

    my $schema = $self->_somi_schema();

    if ( !defined($schema) ) {
        $self->error("Failed to make menu for openapi path $path");
        return $self;
    }

    my $path_node = $schema->{paths}->{"/$path"};
    if ( !defined($path_node) ) {
        $self->error("Failed to make menu for openapi path $path");
        return $self;
    }

    my $emenu = _menu_cmd_exists($dest);

    if ( $path !~ /Table(?=$|[:\/])/ ) {
        ## формирование элементов меню для скалярных величин
        my $cmd_get = $path_node->{'get'};
        if ( defined($cmd_get) && !exists( $emenu->{print} ) ) {
            my $cmd_rsp_schema = $self->_get_cmd_rsp_schema( $schema, $cmd_get );

            # добавляем команду
            my @cmd = ( 'print', { -handler => sub { _print_scalar( $path, @_ ); } } );

            # добавляем описание данных
            my $defs = $self->_cmd_props_to_defs( { value => $cmd_rsp_schema->{properties}->{value} } );
            $cmd[1]->{'value'} = $defs->{value};

            push @$dest, @cmd;
        }
        my $cmd_put = $path_node->{'put'};
        if ( defined($cmd_put) && !exists( $emenu->{set} ) ) {
            my $cmd_rsp_schema = $self->_get_cmd_rsp_schema( $schema, $cmd_put );

            # добавляем команду
            my @cmd = ( 'set', { -handler => sub { _set_scalar( $path, @_ ); } } );

            # добавляем описание данных
            my $defs = $self->_cmd_props_to_defs( { value => $cmd_rsp_schema->{properties}->{value} } );
            $cmd[1]->{'value'} = $defs->{value};

            push @$dest, @cmd;
        }

        return $self;
    }

    ## формирование элементов меню для табличных величин
    my $cmd_delete = $path_node->{'delete'};
    if ( defined($cmd_delete) && !exists( $emenu->{remove} ) ) {

        # добавляем команду
        my @cmd = ( 'remove', { -handler => sub { _remove_entries( $path, @_ ); } } );
        if ( exists( $schema->{paths}->{"/$path/{id}"}->{'delete'} ) ) {

            # формат идентификатора
            $cmd[1]->{''} = { -type => 'string' };
        }
        push @$dest, @cmd;
    }

    my $cmd_get = $path_node->{'get'};
    if ( defined($cmd_get) && !exists( $emenu->{print} ) ) {
        my $cmd_rsp_schema = $self->_get_cmd_rsp_schema( $schema, $cmd_get );

        # добавляем команду
        my @cmd = ( 'print', { -handler => sub { _print_entries( $path, @_ ); } } );
        if ( exists( $schema->{paths}->{"/$path/{id}"}->{'get'} ) ) {

            # формат идентификатора
            $cmd[1]->{''} = { -type => 'string' };

            my $defs =
              $self->_cmd_props_to_defs( $cmd_rsp_schema->{properties}->{value}->{items}->{properties}->{value}->{properties} );
            while ( my ( $pname, $pdef ) = each %$defs ) {
                $cmd[1]->{$pname} = $pdef;
            }
            $cmd[1]->{'fields'} = { -format => 'string', -type => 'array' };
        }

        push @$dest, @cmd;
    }

    my $cmd_find = $path_node->{'get'};
    if ( defined($cmd_find) && !exists( $emenu->{find} ) ) {
        my $cmd_rsp_schema = $self->_get_cmd_rsp_schema( $schema, $cmd_find );

        my @cmd = ( 'find', { '' => { -type => 'string' }, -handler => sub { _find_entries( $path, @_ ); } } );
        my $defs =
          $self->_cmd_props_to_defs( $cmd_rsp_schema->{properties}->{value}->{items}->{properties}->{value}->{properties} );
        while ( my ( $pname, $pdef ) = each %$defs ) {
            $cmd[1]->{$pname} = $pdef;
        }

        push @$dest, @cmd;
    }

    if ( exists( $path_node->{'post'} ) && !exists( $emenu->{add} ) ) {
        my $cmd_post       = $path_node->{'post'};
        my $cmd_req_schema = $self->_get_cmd_req_schema( $schema, $cmd_post );

        my @cmd  = ( 'add', { -handler => sub { _add_entry( $path, @_ ); } } );
        my $defs = $self->_cmd_props_to_defs( $cmd_req_schema->{properties}->{value}->{properties} );
        while ( my ( $pname, $pdef ) = each %$defs ) {
            $cmd[1]->{$pname} = $pdef;
        }

        push @$dest, @cmd;
    }

    if ( exists( $schema->{paths}->{"/$path/{id}"}->{'put'} ) && !exists( $emenu->{set} ) ) {
        my $cmd_put        = $schema->{paths}->{"/$path/{id}"}->{'put'};
        my $cmd_req_schema = $self->_get_cmd_req_schema( $schema, $cmd_put );

        my @cmd  = ( 'set', { '' => { -type => 'string' }, -handler => sub { _set_entry( $path, @_ ); } } );
        my $defs = $self->_cmd_props_to_defs( $cmd_req_schema->{properties}->{value}->{properties} );
        while ( my ( $pname, $pdef ) = each %$defs ) {
            $cmd[1]->{$pname} = $pdef;
        }

        push @$dest, @cmd;
    }

    return $self;
}

sub somi {
    my $self = shift;

    return SOMI::Model::Router->new( { scopes => ['somi.write'] } );
}

sub config {
    my $self = shift;

    return $self->somi->config;
}

sub dbi {
    my $self = shift;

    require SOMI::Conf::DB;

    my ( $prev_euid, $change_euid ) = ( $>, getpwuid($>) eq 'root' );

    if ($change_euid) {

        # set effective user id to somi (required for database access)
        my ( $somi_login, $somi_pass, $somi_uid, $somi_gid ) = getpwnam('somi');
        $> = $somi_uid if defined($somi_uid);
    }

    my ( $dbh, $errstr ) = SOMI::Conf::DB::connect();

    if ($change_euid) {
        $> = $prev_euid;
    }

    return ( $dbh, $errstr );
}

sub is_interactive {
    my $self = shift;

    return $self->{_is_interactive};
}

sub warn {
    my $self = shift;
    $self->log->warn(@_);
    print STDERR $_[0] . "\n" if defined( $_[0] );
}

sub error {
    my $self = shift;
    $self->log->error(@_);
    print STDERR $_[0] . "\n" if defined( $_[0] );
    return 0;
}

sub info {
    my $self = shift;
    $self->log->info(@_);
    print $_[0] . "\n" if defined( $_[0] );
}

sub debug {
    my $self = shift;
    $self->log->debug(@_);
    print $_[0] . "\n" if defined( $_[0] );
}

sub term {
    my $self = shift;

    return $self->{_term} if exists( $self->{_term} ) && defined( $self->{_term} );

    my $term = new Term::ReadLine 'somi-cli';

    $self->{_term} = $term;

    return $self->{_term};
}

sub run {
    my $self = shift;

    if ( exists( $self->{_ARGV} ) && ref( $self->{_ARGV} ) eq 'ARRAY' && scalar( @{ $self->{_ARGV} } ) ) {
        foreach my $cmd ( @{ $self->{_ARGV} } ) {
            if ( $cmd eq '-' ) {

                # команду вычитываем из stdin
                {
                    local $/;
                    $cmd = <STDIN>;
                }
                my ( $cmd_res, $cmd_output ) = $self->execute($cmd);
                print $self->format_output($cmd_output) if defined($cmd_output);
                return 0 unless $cmd_res;
            }
            elsif ( substr( $cmd, 0, 1 ) eq '@' ) {
                my $cmd_file_name = substr( $cmd, 1 );
                $self->error("failed to execute file: $cmd_file_name") and return 0 unless $self->do($cmd_file_name);
            }
            else {
                my ( $cmd_res, $cmd_output ) = $self->execute($cmd);
                print $self->format_output($cmd_output) if defined($cmd_output);
                return 0 unless $cmd_res;
            }
        }
        return 1;
    }

    $self->{_is_interactive} = 1;

    if ( -f $self->{_INPUTRC} ) {
        $self->do( $self->{_INPUTRC} );
    }

    # ??
    my $attribs = $self->term->Attribs;

    # disable implicit add_history() call
    $self->term->MinLine(undef);

    # get rid of prompt underline
    $self->term->Attribs->ornaments(0);

    $self->term->stifle_history( $self->{_HISTSIZE} );
    if ( -f $self->{_HISTFILE} ) {
        $self->term->ReadHistory( $self->{_HISTFILE} )
          or $self->warn("dcmcli: cannot read history file: $!");
    }

    #    $attribs->{attempted_completion_function} = \&attempt_perl_completion;
    #    $attribs->{special_prefixes} = '$@%&';
    #    $attribs->{completion_display_matches_hook} = \&perl_symbol_display_match_list;

    #    $attribs->{completion_function} = \&cli_completion;
    $attribs->{completion_function} = sub { $self->completion(@_); };

    #    $attribs->{completion_function} = sub { qw/hello world/; };

    # See http://perldoc.perl.org/perlipc.html#Deferred-Signals-%28Safe-Signals%29
    # was '$SIG{INT} = sub { ...'
    sigaction SIGINT, new POSIX::SigAction sub {
        $self->term->modifying;
        $self->term->delete_text;
        $attribs->{point} = $attribs->{end} = 0;
        $self->term->redisplay;
    } or die "Error setting SIGINT handler: $!\n";

    my $num_errors = 0;

    my ($command_raw);

    while ( defined( $command_raw = $self->reader ) ) {
        my $command = decode_utf8($command_raw);
        my ( $cmd_res, $cmd_output ) = $self->execute($command);

        if ( defined($cmd_output) ) {
            $cmd_output = $self->format_output($cmd_output);
            $cmd_output = encode( "UTF-8", $cmd_output );
            my $do_less = 0;
            if ( open( my $fh, '<', \$cmd_output ) ) {
                my $num_lines = 0;
                while (<$fh>) {
                    $num_lines++;
                    if ( $num_lines >= 80 ) {
                        $do_less = 1;
                        last;
                    }
                }
                close($fh);
            }
            if ($do_less) {
                if ( open my $fh => "| /usr/bin/less -X" ) {
                    print $fh $cmd_output;
                    close $fh;
                }
                else {
                    $self->term->OUT->print("$cmd_output\n");
                }
            }
            else {
                $self->term->OUT->print("$cmd_output\n");
            }
        }

        $num_errors++ unless $cmd_res;
    }
    $self->quit();

    return 1;
}

sub quit {
    my $self = shift;

    $self->term->WriteHistory( $self->{_HISTFILE} )
      or $self->warn("dcmcli: cannot write history file: $!");
}

sub reader {
    my $self = shift;

    my ( $line, $command );
    $command = '';
    while (1) {
        $line = $self->term->readline( $command ? $self->{_PS2} : $self->prompt( $self->{_PS1} ) );
        return undef unless ( defined $line );

        if ( $line =~ /\\$/ ) {
            chop $line;
            $command = $command ? $command . " $line" : $line;
        }
        else {
            $command = $command ? $command . " $line" : $line;
            $self->term->addhistory($command) if ( length($command) > 0 );
            return $command;
        }
    }
}

sub prompt {
    my $self = shift;

    local ($_) = @_;

    # if reference to a subroutine return the return value of it
    return &$_ if ( ref($_) eq 'CODE' );

    # \h: hostname, \u: username, \w: package name, \!: history number
    #    s/\\h/$HOSTNAME/g;
    #    s/\\u/$LOGNAME/g;
    #    s/\\w/$CWP/g;
    #    s/\\!/$self->term->Attribs->{history_base} + $self->term->Attribs->{history_length}/eg;
    #    $_;

    my $s = '[' . $self->{_title} . "] ";

    foreach my $p ( @{ $self->{_cli_path} } ) {
        $s .= "/$p";
    }
    $s .= '> ';

    return $s;
}

# run set of commands from input file
sub do {
    my $self     = shift;
    my $filename = shift;

    if ( !open( F, "<$filename" ) ) {
        $self->error( "Failed to open file $filename: " . $! );
        return 0;
    }

    while (<F>) {
        chomp;
        my ( $cmd_res, $cmd_output ) = $self->execute($_);
        print $self->format_output($cmd_output) if ( defined($cmd_output) );
    }

    close(F);

    return 1;
}

sub cmd_split {
    my $self = shift;
    my $line = shift;

    # todo: implement own command line splitting with \" and \' handling
}

#in:
# $_[0] = ref to hash of results
# $_[1] = parameter name
# $_[2] = parameter value (can be undef)
# $_[3] = parameter definition hash
#out:
# bool - success
sub parse_cmd_param {
    my $eparams = shift;
    my $name    = shift;
    my $value   = shift;
    my $def     = shift;

    my $out = $eparams;

    if ( ref($def) eq 'ARRAY' ) {

        # enumeration
        foreach my $e ( @{$def} ) {
            if ( $value eq $e ) {
                $eparams->{$name} = $value;
                return 1;
            }
        }
        return 0;
    }
    elsif ( ref($def) eq 'HASH' ) {
        return 0 unless exists( $def->{-type} ) && length( $def->{-type} );
        my $format = $def->{-format} // '';
        my $type   = $def->{-type};

        if ( defined($type) ) {
            return 0 if $type eq 'array' && ref($value) ne 'ARRAY';
        }

        if ( $format eq 'variable' ) {

            # полагаем что type == object
            return 0 unless defined($value) && length($value);
            my @value_chars = unpack( "W*", $value );
            my @value_parts;

            my ( $i, $pos, $v, $esc_found ) = ( 0, 0, '', 0 );
            for ( $i = 0 ; $i < scalar(@value_chars) ; $i++ ) {
                if ( !$esc_found ) {
                    if ( $value_chars[$i] == ord(':') ) {
                        push @value_parts, $v;
                        $v = '';
                    }
                    elsif ( $value_chars[$i] == ord('\\') ) {
                        $esc_found = 1;
                    }
                    else {
                        $v .= chr( $value_chars[$i] );
                    }
                }
                else {
                    $v .= chr( $value_chars[$i] );
                    $esc_found = 0;
                }
            }
            push @value_parts, $v if length($v);

            return 0 unless scalar(@value_parts) >= 2;

            if ( exists( $eparams->{$name} ) ) {
                $out = $eparams->{$name};
                return 0 if ref($out) ne 'HASH';
            }
            else {
                $out = {};
                $eparams->{$name} = $out;
            }

            if ( scalar(@value_parts) == 3 ) {
                $name   = $value_parts[0];
                $format = $value_parts[1];
                $value  = $value_parts[2];
            }
            else {
                $name  = $value_parts[0];
                $value = $value_parts[1];
            }
        }

        if ( $format eq 'duration' ) {

            # полагаем что type == integer

            if ( $value eq 'off' ) {

                # no schedule
                $value = -1;
            }
            elsif ( $value =~ /^(\d+)[mM]$/i ) {

                # minutes
                $value = $1 * 60;
            }
            elsif ( $value =~ /^(\d+)s{0,1}$/i ) {

                # seconds
                $value = $1;
            }
            elsif ( $value =~ /^(\d+)h$/i ) {

                # hours
                $value = $1 * 60 * 60;
            }
            elsif ( $value =~ /^(\d+)d$/i ) {

                # days
                $value = $1 * 60 * 60 * 24;
            }
            elsif ( $value =~ /^(\d+)w$/i ) {

                # weeks
                $value = $1 * 60 * 60 * 24 * 7;
            }
            elsif ( $value =~ /^(\d+)h(\d+)m$/i ) {

                # hours + mins
                return 0 if ( $2 > 59 );
                $value = ( $1 * 60 + $2 ) * 60;
            }
            elsif ( $value =~ /^(\d+)d(\d+)h$/i ) {

                # days + hours
                return 0 if ( $2 > 23 );
                $value = ( $1 * 24 + $2 ) * 60 * 60;
            }
            elsif ( $value =~ /^(\d+)d(\d+)h(\d+)m$/i ) {

                # days + hours + mins
                return 0 if ( $2 > 23 ) || ( $3 > 59 );
                $value = ( ( $1 * 24 + $2 ) * 60 + $3 ) * 60;
            }
            else {
                return 0;
            }
        }
        elsif ( $type eq 'integer' ) {
            return 0 unless $value =~ /^[\+-]{0,1}\d+$/;
            $value += 0;
        }
        elsif ( $type eq 'number' ) {
            return 0 unless $value =~ /^[\+-]{0,1}\d+(?:\.\d+)$/;
            $value += 0;
        }
        elsif ( $type eq 'boolean' ) {
            if ( $value =~ /^yes$/i ) {
                $value = 1;
            }
            elsif ( $value =~ /^no$/i ) {
                $value = 0;
            }
            else {
                return 0;
            }
        }
        elsif ( $type eq 'string' ) {
            if ( $format eq 'bytes' ) {
                $value = SOMI::Utils::Units::parseSize($value);
            }
        }
        elsif ( $format eq 'url' ) {
            $value = uri_unescape($value);
        }
    }
    else {
        # unsupported param type
        return 0;
    }

    $out->{$name} = $value;

    return 1;
}

sub _fix_param_value {
    my $param_value = shift;

    my $file_source = 0;

    if ( substr( $param_value, 0, 1 ) eq '@' ) {
        $file_source = 1;
        $param_value = substr( $param_value, 1 );
    }
    if ( $param_value =~ /^\"(.*)\"$/ ) {
        $param_value = $1;
    }
    if ($file_source) {
        my $filename = $param_value;
        $param_value = SOMI::Utils::File::get_text($filename);
        if ( !defined($param_value) ) {
            return ( undef, "failed to read value from file $filename" );
        }
    }
    return ( $param_value, undef );
}

sub execute {
    my $self    = shift;
    my $command = shift;
    my $cpath   = shift;

    my ( $command_result, $command_output ) = ( 0, '' );

    # clear text line from unwanted elements
    my $s = $command;
    $s =~ s/^\s+//;
    $s =~ s/\s+$//;
    $s =~ s/\s{2,}/ /g;

    return ( 1, '' ) if $s =~ /^#/;
    return ( 1, '' ) if length($s) == 0;

    my @p;

    my $m = $self->{_menu};

    if ( $s eq '/' ) {
        $self->{_cli_path} = [] unless defined($cpath);
        return ( 1, undef );
    }

    # append current path if command is not starting with /
    if ( substr( $s, 0, 1 ) ne '/' ) {
        if ( ref($cpath) eq 'ARRAY' ) {
            @p = @$cpath;
        }
        else {
            @p = @{ $self->{_cli_path} };
        }
    }

    # remove heading /
    $s =~ s/^\/+//;

    my ( @r, $i, $cmd_name, $found );
    if ( scalar(@p) ) {

        # first go throuh current active path if it set
        for ( $i = 0 ; $i < scalar(@p) ; $i++ ) {
            $found = 0;
            last if length( $p[$i] ) == 0;

            # we don't want to see commands starting with -
            last if $p[$i] =~ /^-/;

            last unless exists( $m->{ $p[$i] } );
            $found = 1;

            $m = $m->{ $p[$i] };

            if ( exists( $m->{node} ) ) {
                $m = $m->{node};
            }
            else {
                $m        = $m->{command};
                $cmd_name = $p[$i];
                last;
            }
        }

        if ( !$found ) {
            $self->error("bad command name 1 $command");
            return ( 0, undef );
        }
    }

    # parse and append path from current line
    while ( $s =~ /([\w-]+)/g ) {
        $i = pos $s;

        $found = 0;
        last if length($1) == 0;

        # we don't want to see commands starting with -
        last if $1 =~ /^-/;

        last unless exists( $m->{$1} );
        $found = 1;

        $m = $m->{$1};

        if ( exists( $m->{node} ) ) {
            $m = $m->{node};
            push @p, $1;
        }
        else {
            $m        = $m->{command};
            $cmd_name = $1;
            last;
        }
    }

    if ( !$found ) {
        $self->error("bad command name $command");
        return ( 0, undef );
    }

    if ( defined($cmd_name) ) {
        if ( exists( $m->{-handler} ) ) {

            # parse command parameters if exists
            my $eparams = {};
            $eparams->{_base_path} = $self->{_path};

            $s = substr $s, $i;

            my ( $sub_params, $parse_error ) = SOMI::CLI::Parser->new->params($s);
            if ( defined($parse_error) ) {
                $self->error("failed to parse command parameters: $parse_error");
                return ( 0, undef );
            }
            for ( my $i = 0 ; $i < scalar(@$sub_params) ; $i++ ) {
                my $param_type  = $sub_params->[$i]->[0];
                my $param_name  = $sub_params->[$i]->[1];
                my $param_value = $sub_params->[$i]->[2];
                my $param_start = $sub_params->[$i]->[3];
                my $param_stop  = $sub_params->[$i]->[4];

                if ( $param_type eq 'sub' ) {
                    my ( $cmd_res, $cmd_value ) = $self->execute( $param_value, \@p );
                    return ( $cmd_res, $cmd_value ) unless $cmd_res;

                    # под-команда может вернуть только тип 'value'
                    $param_type  = 'value';
                    $param_name  = '';
                    $param_value = $cmd_value;
                }

                if ( ref($param_value) eq 'ARRAY' ) {
                    for ( my $j = 0 ; $j < scalar(@$param_value) ; $j++ ) {
                        my ( $v, $c ) = _fix_param_value( $param_value->[$j] );
                        if ( !defined($v) ) {
                            $self->error("parameter $param_name: $c");
                            return ( 0, undef );
                        }
                        $param_value->[$j] = $v;
                    }
                }
                else {
                    my ( $v, $c ) = _fix_param_value($param_value);
                    if ( !defined($v) ) {
                        $self->error("parameter $param_name: $c");
                        return ( 0, undef );
                    }
                    $param_value = $v;
                }

                if ( !parse_cmd_param( $eparams, $param_name, $param_value, $m->{$param_name} ) ) {
                    $self->error( "invalid parameter $param_name="
                          . ( defined($param_value) ? $param_value : '' )
                          . ", command name $cmd_name" );
                    return ( 0, undef );
                }
            }

            # set missing parameters having default value
            foreach my $param_name ( keys( %{$m} ) ) {
                next if $param_name eq '-handler';

                next unless ref( $m->{$param_name} ) eq 'HASH';

                if ( !exists( $eparams->{$param_name} ) ) {
                    if ( exists( $m->{$param_name}->{default} ) ) {
                        my $param_value = $m->{$param_name}->{default};

                        if ( !parse_cmd_param( $eparams, $param_name, $param_value, $m->{$param_name} ) ) {
                            $self->error( "invalid parameter $param_name="
                                  . ( defined($param_value) ? $param_value : '' )
                                  . ", command name $cmd_name" );
                            return ( 0, undef );
                        }
                    }
                    else {
                        if ( exists( $m->{$param_name}->{required} ) && $m->{$param_name}->{required} ) {
                            $self->error("parameter '$param_name' is required !");
                            return ( 0, undef );
                        }
                    }
                }
            }
            ( $command_result, $command_output ) = $m->{-handler}->( $self, $eparams, $m );
        }
        else {
            $self->error("bogus (no handler) command name $cmd_name");
        }
    }
    else {
        if ( $i = length($s) ) {
            $self->{_cli_path} = \@p unless defined($cpath);
        }
        else {
            $self->error("bad command name $command");
        }
    }

    return ( $command_result, $command_output );
}

sub completion {
    my $self = shift;
    my ( $text, $line, $start ) = @_;

    my @p;

    my $m = $self->{_menu};

    # clear text line from unwanted elements
    my $s = $line;
    $s =~ s/^\s+//;
    $s =~ s/\s+$//;
    $s =~ s/\s{2,}/ /g;

    my $has_root;

    # append current path if command is not starting with /
    if ( substr( $s, 0, 1 ) ne '/' ) {
        @p = @{ $self->{_cli_path} };
    }
    else {
        $has_root = 1;
    }

    # remove heading /
    $s =~ s/^\/+//;

    my $sa = index( $s, ' ', $start );
    if ( $sa > 0 ) {

        # remove all trailing elements after $start, we dont need it for completion (at least for now)
        $s = substr( $s, 0, $sa );
    }

    # parse and append path from current line
    push @p, split( /\s|\//, $s );

    my ( @r,     $i );
    my ( $found, $is_cmd ) = ( 0, 0 );

    for ( $i = 0 ; $i < scalar(@p) ; $i++ ) {
        last if length( $p[$i] ) == 0;

        # we don't want to see commands starting with -
        last if $p[$i] =~ /^-/;

        last unless exists( $m->{ $p[$i] } );
        $found = 1;

        $m = $m->{ $p[$i] };

        if ( exists( $m->{node} ) ) {
            $m = $m->{node};
        }
        else {
            $m      = $m->{command};
            $is_cmd = 1;
            last;
        }
    }

    my $ttext = $text;
    $ttext =~ s/^\/+//;

    if ($is_cmd) {
        my $ss = $p[-1];
        if ( $ss =~ /^([\w\-_]+)=([\w\-_]*)$/ ) {
            if ( exists( $m->{$1} ) ) {
                if ( ref( $m->{$1} ) eq 'ARRAY' ) {
                    foreach my $sn ( @{ $m->{$1} } ) {
                        push @r, $sn if length($2) == 0 || index( $sn, $2 ) == 0;
                    }
                }
                elsif ( ref( $m->{$1} ) eq 'HASH' ) {
                    if ( exists( $m->{$1}->{-format} ) ) {
                        my $pformat = $m->{$1}->{-format};
                        if ( $pformat eq 'boolean' ) {
                            push( @r, ( 'yes', 'no' ) );
                        }
                        elsif ( $pformat eq 'storage-name' ) {
                            my $storages = SOMI::Model::Storages->new;
                            if ( defined($storages) ) {
                                for ( my $i = 0 ; $i < $storages->num ; $i++ ) {
                                    my $storage = $storages->storage($i);
                                    if ( defined($storage) ) {
                                        push @r, $storage->name;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        else {
            foreach my $k ( keys( %{$m} ) ) {
                push( @r, $k . '=' ) if length($k) && $k !~ /^\-/ && ( !length($text) || index( $k, $ttext ) == 0 );
            }
        }
    }
    else {
        foreach my $k ( keys( %{$m} ) ) {
            push( @r, ( $has_root && !$found ) ? "/$k" : "$k" ) if $k !~ /^\-/ && ( !length($text) || index( $k, $ttext ) == 0 );
        }
    }

    # put space at end of command if we don't have other variants
    if ( !scalar(@r) && length($ttext) && ( $i + 1 ) == scalar(@p) ) {
        push( @r, "$ttext" );
    }

    return @r;
}

# возвращает список идентификаторов переданных в параметрах
# например
# /storage/print 1
# /storage/print (1,5,10)
sub get_param_ids {
    my $self   = shift;
    my $params = shift // {};

    my %ids;

    if ( ref($params) eq 'HASH' && exists( $params->{''} ) && length( $params->{''} ) ) {
        my $id = $params->{''};
        if ( ref($id) eq 'ARRAY' ) {
            foreach my $i (@$id) {
                $ids{$i} = 1;
            }
        }
        else {
            $ids{$id} = 1;
        }
        my @sids = sort { $a <=> $b } keys %ids;
        return \@sids;
    }
    return undef;
}

# превращает список параметров в запись для табличной операции (add, set)
sub get_param_entry {
    my $self   = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $entry = {};

    # перечисляем список параметров
    foreach my $param_name ( keys %$params ) {

        # с пустым именем у нас идут идентификаторы записей, пропускаем
        next if length($param_name) == 0;

        # пропускаем также внутренние переменные
        next if substr( $param_name, 0, 1 ) eq '_';

        my $param_define = $defs->{$param_name};
        return ( undef, "Parameter $param_name not defined" ) unless defined($param_define);

        if ( ref($param_define) eq 'ARRAY' ) {

            # enum
            $entry->{$param_name} = $params->{$param_name};
        }
        else {
            my $param_type = $param_define->{'-type'} // $param_define->{'-format'};
            if ( $param_type eq 'array' ) {
                $entry->{$param_name} = $params->{$param_name};
            }
            elsif ( $param_type eq 'boolean' ) {
                $entry->{$param_name} = $params->{$param_name} ? JSON::true : JSON::false;
            }
            elsif ( $param_type eq 'integer' ) {
                $entry->{$param_name} = $params->{$param_name} + 0;
            }
            else {
                # всё остальное считаем за строку
                $entry->{$param_name} = '' . $params->{$param_name};
            }
        }
    }

    return ( $entry, undef );
}

sub _format_table_field {
    my ( $value, $name, $def ) = @_;

    return $value unless ref($def) eq 'HASH';

    my $format = $def->{-format} // '';
    my $type   = $def->{-type}   // '';

    if ( $format eq 'bytes' ) {
        $value = SOMI::Utils::Units::formatSize($value);
    }
    elsif ( $format eq 'duration' ) {
        if ( $value < 0 ) {
            $value = 'off';
        }
        else {
            $value = SOMI::Utils::Units::formatTime($value);
        }
    }
    elsif ( $format eq 'time-stamp' ) {
        if ( !$value ) {
            $value = '';
        }
        else {
            $value = POSIX::strftime( '%Y-%m-%d %H:%M:%S', localtime($value) );
        }
    }
    elsif ( $type eq 'boolean' ) {
        $value = $value ? 'yes' : 'no';
    }
    elsif ( $type eq 'object' && ref($value) eq 'HASH' ) {
        my $str = '';
        foreach my $k ( sort { $a cmp $b } keys %$value ) {
            $str .= ',' if length($value);
            $str .= "$k='" . $value->{$k} . "\'";
        }
        $value = $str;
    }

    return $value;
}

sub format_output {
    my $self   = shift;
    my $output = shift;

    if ( ref($output) eq 'ARRAY' ) {
        my $buf = '';
        for ( my $i = 0 ; $i < scalar(@$output) ; $i++ ) {
            $buf .= $output->[$i] . "\n";
        }
        return $buf;
    }

    return $output;
}

sub print_scalar {
    my $self    = shift;
    my $scalar  = shift;
    my $defs    = shift;
    my $mapping = shift;

    return '' unless defined($scalar);

    my $v = _format_table_field( $scalar, 'value', $defs->{'value'} );
    if ( ref($v) eq 'ARRAY' ) {
        $v = join ',', @$v;
    }

    return '' unless defined($v);

    return "$v\n";
}

sub print_table {
    my $self    = shift;
    my $table   = shift;
    my $defs    = shift;
    my $mapping = shift;

    return "" unless defined($table) && scalar(@$table);

    require Text::Table;

    if ( !defined($mapping) ) {
        $mapping = [];
        if ( scalar(@$table) ) {
            my $rec = $table->[0]->{value};
            if ( defined($rec) ) {
                foreach my $col ( sort { $a cmp $b } keys %$rec ) {
                    push @$mapping, [ $col, $col ];
                }
            }
        }
    }

    my @cols = ( \'| ', { title => 'id' } );
    foreach my $f ( @{$mapping} ) {
        push @cols, ( \'| ', { title => $f->[1] } );
    }

    my $tb = Text::Table->new(@cols);
    my @data;
    foreach my $entry (@$table) {
        my ( $key, $rec ) = ( $entry->{id}, $entry->{value} );

        my @row = ($key);
        foreach my $f (@$mapping) {
            my $v = _format_table_field( $rec->{ $f->[0] }, $f->[0], $defs->{ $f->[0] } );
            if ( ref($v) eq 'ARRAY' ) {
                $v = join ',', @$v;
            }
            if ( defined($v) ) {
                push @row, $v;
            }
            else {
                push @row, $rec->{ $f->[0] };
            }
        }
        push @data, \@row;
    }

    $tb->load( sort { $a->[0] <=> $b->[0] } @data );

    return "$tb";
}

sub print_data {
    my $self    = shift;
    my $records = shift;
    my $columns = shift;

    return "" unless defined($records);

    require Text::Table;

    my @cols;

    foreach (@$columns) {
        push @cols, ( \'| ', { title => $_->[1] } );
    }

    my $tb = Text::Table->new(@cols);
    my @data;
    foreach my $rec (@$records) {
        my @row;
        foreach my $f (@$columns) {
            my $v;
            if ( scalar( @{$f} ) > 2 ) {
                $v = _format_table_field( $rec->{ $f->[0] }, $f->[0], $f->[2] );
            }
            else {
                $v = $rec->{ $f->[0] };
                if ( ref($v) eq 'ARRAY' ) {
                    $v = join ',', @$v;
                }
            }
            if ( defined($v) ) {
                push @row, $v;
            }
            else {
                push @row, $rec->{ $f->[0] };
            }
        }
        push @data, \@row;
    }

    $tb->load(@data);

    return "$tb";
}

1;
__END__

=head1 NAME
SOMI::CLI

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
