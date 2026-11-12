#!/usr/bin/perl

# утилита генерации openapi описания для обращения к свойствам СОМИ на основе нескольких json schemas

use strict;
use warnings;

use File::Basename;
use Getopt::Long;
use Clone qw(clone);
use JSON;

push @INC, dirname(__FILE__);

my ( $output_file, %mt_args );

GetOptions(
    '-o=s'   => \$output_file,
    'arg=s%' => sub { push( @{ $mt_args{ $_[1] } }, $_[2] ) }
);

my $tmpl_file_path = $ARGV[0];

my $schemas = [];

# грузим все предоставленные схемы скаляров и таблиц
if ( exists( $mt_args{schema} ) && scalar( @{ $mt_args{schema} } ) ) {
    my $schema_file_paths = $mt_args{schema};

    foreach my $schema_file_path (@$schema_file_paths) {

        die "Missing schema file $schema_file_path" unless -f $schema_file_path;

        # грузим описание структуры данных из схемы
        my $ft_json = JSON->new->allow_nonref;

        if ( open( my $fh, '<:encoding(UTF-8)', $schema_file_path ) ) {
            my $ft_doc;

            while (<$fh>) {
                $ft_doc .= $_;
            }

            my $schema = $ft_json->decode($ft_doc);

            die "Failed to load $schema_file_path" unless defined($schema);
            push @$schemas, $schema;

            close $fh;
        }
    }
}

my $template;

if ( -f $tmpl_file_path ) {
    my $ft_json = JSON->new->allow_nonref;

    if ( open( my $fh, '<:encoding(UTF-8)', $tmpl_file_path ) ) {
        my $ft_doc;

        while (<$fh>) {
            $ft_doc .= $_;
        }

        $template = $ft_json->decode($ft_doc);

        close $fh;
    }
}

die "Failed to load openapi template" unless defined($template);

my $res = $template;

my $defaultResponse = {
    'description' => 'error payload',
    'content'     => {
        'text/html' => {
            'schema' => {
                '$ref' => '../../schemas/common.yaml#/$defs/ErrorMessage'
            }
        }
    }
};

my %tags;

# проходим по схемам и переносим их в openapi
foreach my $schema (@$schemas) {
    my $id = $schema->{"\$id"};
    $id =~ s/^.*\/([^\/]+)$/$1/g;
    my $schema_id = ucfirst $id;

    if ( $id =~ /Table$/ ) {
        my $table_id   = $schema_id;
        my $entry_id   = $schema_id =~ s/Table$/Entry/gr;
        my $entries_id = $schema_id =~ s/Table$/Entries/gr;

        my $id_schema;

        if ( ( $schema->{idType} // 'numeric' ) eq 'numeric' ) {
            $id_schema = { 'type' => 'integer', 'minimum' => 0, 'format' => 'uint64' };
        }
        else {
            $id_schema = { 'type' => 'string', 'maxLength' => 255 };
        }

        my ( $get_schema_name, $put_schema_name, $post_schema_name );

        # собираем компоненты для tags
        my $tag = $schema->{'x-tag'};
        if ( defined($tag) && length($tag) ) {
            $tags{$tag} = $schema->{'description'} // '';
        }

        # чтение таблицы разрешено ?
        if ( !$schema->{writeOnly} ) {

            # схема для GET
            my $read_schema = clone($schema);
            foreach my $name ( keys %{ $schema->{properties} } ) {

                # вычисляем разрешение для свойства
                my ( $readAllowed, $writeAllowed, $createAllowed ) = getPropertyPermissions( $read_schema->{properties}->{$name} );

                # удаляем поля запрещенные для чтения
                delete $read_schema->{properties}->{$name} unless $readAllowed;
            }

            # это для get не нужно
            delete $read_schema->{required};
            $get_schema_name = 'sr_' . $schema_id;
            $res->{components}->{schemas}->{$get_schema_name} = $read_schema;
        }

        # изменение таблицы разрешено ?
        if ( !$schema->{readOnly} ) {

            # схема для PUT
            my $found_create_only = 0;
            my $write_schema      = clone($schema);
            foreach my $name ( keys %{ $schema->{properties} } ) {

                # вычисляем разрешение для свойства
                my ( $readAllowed, $writeAllowed, $createAllowed ) = getPropertyPermissions( $write_schema->{properties}->{$name} );

                # нужно удалить поля которые нельзя изменять
                if ( !$writeAllowed ) {
                    delete $write_schema->{properties}->{$name};
                }

                if ( !$writeAllowed && $createAllowed ) {

                    # это схема для установки значений существующей записи (PUT)
                    # поэтому createOnly поле нужно также удалить из "required"
                    # и если "required" окажется пустым то и его тоже
                    if ( exists( $write_schema->{required} ) ) {
                        for ( my $j = 0 ; $j < scalar( @{ $write_schema->{required} } ) ; $j++ ) {
                            if ( $write_schema->{required}->[$j] eq $name ) {
                                splice( @{ $write_schema->{required} }, $j, 1 );
                                last;
                            }
                        }
                        if ( scalar( @{ $write_schema->{required} } ) == 0 ) {
                            delete $write_schema->{required};
                        }
                    }

                    # ставим признак наличия поля разрешенного только для создания
                    $found_create_only = 1;
                }
            }
            $put_schema_name = 'sw_' . $schema_id if scalar( keys %{ $write_schema->{properties} } );

            $res->{components}->{schemas}->{$put_schema_name} = $write_schema if ($put_schema_name);

            if ( !$found_create_only ) {

                # хорошие новости! полей createOnly не было можно поделить put схему и для post
                $post_schema_name = $put_schema_name if ($put_schema_name);
            }
            else {
                my $add_schema = clone($schema);
                foreach my $name ( keys %{ $schema->{properties} } ) {

                    # вычисляем разрешение для свойства
                    my ( $readAllowed, $writeAllowed, $createAllowed ) =
                      getPropertyPermissions( $add_schema->{properties}->{$name} );

                    # нужно удалить readOnly поля
                    delete $add_schema->{properties}->{$name} if !$writeAllowed && !$createAllowed;
                }
                $post_schema_name = 'sa_' . $schema_id                           if scalar( keys %{ $add_schema->{properties} } );
                $res->{components}->{schemas}->{$post_schema_name} = $add_schema if ($post_schema_name);
            }
        }

        my $actions = {};

        if ($get_schema_name) {
            $actions->{get} = {
                'operationId' => "get$schema_id",
                'description' => "Returns all entries from $id",
                'summary'     => 'Returns all entries',
                'responses'   => {
                    '200' => {
                        'description' => 'A list of records',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'allOf' => [
                                        { '$ref' => '../../schemas/common.yaml#/$defs/ResourceIdentifier' },
                                        {
                                            'type'       => 'object',
                                            'properties' => {
                                                'value' => {
                                                    'type'  => 'array',
                                                    'items' => {
                                                        'allOf' => [
                                                            { '$ref' => '../../schemas/common.yaml#/$defs/ResourceDateTime' },
                                                            { '$ref' => '../../schemas/common.yaml#/$defs/ResourceIdentifier' },
                                                            { '$ref' => '../../schemas/common.yaml#/$defs/ResourceAuthors' },
                                                            {
                                                                'type'       => 'object',
                                                                'properties' => {
                                                                    'id'    => $id_schema,
                                                                    'value' => { '$ref' => "#/components/schemas/$get_schema_name" }
                                                                }
                                                            }
                                                        ]
                                                    }
                                                }
                                            }
                                        }
                                    ]
                                }
                            }
                        }
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    'default' => $defaultResponse
                }
            };
            $actions->{get}->{tags} = [$tag] if defined($tag) && length($tag);
        }

        if ($post_schema_name) {
            $actions->{post} = {
                'operationId' => "add$entry_id",
                'description' => 'Add a new record',
                'summary'     => 'Add a new record',
                'requestBody' => {
                    'required' => \1,
                    'content'  => {
                        'application/json' => {
                            'schema' => {
                                'type'       => 'object',
                                'properties' => {
                                    'value' => {
                                        '$ref' => "#/components/schemas/$post_schema_name"
                                    }
                                }
                            }
                        }
                    }
                },
                'responses' => {
                    '201' => {
                        'description' => 'CREATED',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'type'       => 'object',
                                    'properties' => {
                                        'id'    => $id_schema,
                                        'value' => {
                                            '$ref' => "#/components/schemas/$get_schema_name"
                                        }
                                    }
                                }
                            }
                        }
                    },
                    '400' => {
                        'description' => 'Invalid ID supplied'
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    '404' => {
                        'description' => 'Entry not found'
                    },
                    '422' => {
                        'description' => 'Data validation failed',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    '$ref' => '../../schemas/common.yaml#/$defs/ErrorMessage'
                                }
                            }
                        }
                    },
                    'default' => $defaultResponse
                }
            };
            $actions->{post}->{tags} = [$tag] if defined($tag) && length($tag);
        }

        if ( !$schema->{readOnly} ) {
            $actions->{'delete'} = {
                'operationId' => "delete$table_id",
                'description' => 'Delete all records',
                'summary'     => 'Delete all records',
                'responses'   => {
                    '204' => {
                        'description' => 'DELETED'
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    'default' => $defaultResponse
                }
            };
            $actions->{delete}->{tags} = [$tag] if defined($tag) && length($tag);
        }

        $res->{paths}->{"/$id"} = $actions;

        $actions = {};

        {
            $actions->{get} = {
                'operationId' => "get$entry_id",
                'summary'     => "Finds $entry_id by ID",
                'description' => "Returns a single $entry_id",
                'responses'   => {
                    '200' => {
                        'description' => 'record',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'allOf' => [
                                        { '$ref' => '../../schemas/common.yaml#/$defs/ResourceDateTime' },
                                        { '$ref' => '../../schemas/common.yaml#/$defs/ResourceIdentifier' },
                                        { '$ref' => '../../schemas/common.yaml#/$defs/ResourceAuthors' },
                                        {
                                            'type'       => 'object',
                                            'properties' => {
                                                'id'    => $id_schema,
                                                'value' => { '$ref' => "#/components/schemas/$get_schema_name" }
                                            }
                                        }
                                    ]
                                }
                            }
                        }
                    },
                    '400' => {
                        'description' => 'Invalid ID supplied'
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    '404' => {
                        'description' => 'Entry not found'
                    },
                    'default' => $defaultResponse
                },
                'parameters' => [
                    {
                        'name'        => 'id',
                        'in'          => 'path',
                        'description' => 'ID of entry that needs to be fetched',
                        'required'    => \1,
                        'schema'      => $id_schema
                    }
                ]
            };
            $actions->{get}->{tags} = [$tag] if defined($tag) && length($tag);
        }

        if ($put_schema_name) {
            $actions->{put} = {
                'operationId' => "update$entry_id",
                'description' => 'Update an existing entry by Id',
                'summary'     => 'Update an existing entry',
                'requestBody' => {
                    'required' => \1,
                    'content'  => {
                        'application/json' => {
                            'schema' => {
                                'type'       => 'object',
                                'properties' => {
                                    'value' => {
                                        '$ref' => "#/components/schemas/$put_schema_name"
                                    }
                                }
                            }
                        }
                    }
                },
                'responses' => {
                    '200' => {
                        'description' => 'UPDATED',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'type'       => 'object',
                                    'properties' => {
                                        'id'    => $id_schema,
                                        'value' => {
                                            '$ref' => "#/components/schemas/$get_schema_name"
                                        }
                                    }
                                }
                            }
                        }
                    },
                    '400' => {
                        'description' => 'Invalid ID supplied'
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    '404' => {
                        'description' => 'Entry not found'
                    },
                    '422' => {
                        'description' => 'Data validation failed',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    '$ref' => '../../schemas/common.yaml#/$defs/ErrorMessage'
                                }
                            }
                        }
                    },
                    'default' => $defaultResponse
                },
                'parameters' => [
                    {
                        'name'        => 'id',
                        'in'          => 'path',
                        'description' => 'ID of entry that needs to be changed',
                        'required'    => \1,
                        'schema'      => $id_schema
                    }
                ]
            };
            $actions->{put}->{tags} = [$tag]
              if defined($tag) && length($tag);
        }

        if ( !$schema->{readOnly} ) {
            $actions->{'delete'} = {
                'operationId' => "delete$entry_id",
                'description' => 'Delete entry',
                'summary'     => 'Delete entry by ID',
                'responses'   => {
                    '204' => {
                        'description' => 'DELETED'
                    },
                    '400' => {
                        'description' => 'Invalid ID supplied'
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    '404' => {
                        'description' => 'Entry not found'
                    },
                    'default' => $defaultResponse
                },
                'parameters' => [
                    {
                        'name'        => 'id',
                        'in'          => 'path',
                        'description' => 'ID of entry that needs to be deleted',
                        'required'    => \1,
                        'schema'      => $id_schema
                    }
                ]
            };
            $actions->{delete}->{tags} = [$tag] if defined($tag) && length($tag);
        }

        $res->{paths}->{"/$id/{id}"} = $actions;

        $actions = {};

        {
            $actions->{get} = {
                'operationId' => "get${entry_id}Batch",
                'summary'     => "Gets a bunch of $entries_id by IDs",
                'description' => "Returns a set of $entries_id",
                'responses'   => {
                    '200' => {
                        'description' => 'record',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'allOf' => [
                                        { '$ref' => '../../schemas/common.yaml#/$defs/ResourceIdentifier' },
                                        {
                                            'type'       => 'object',
                                            'properties' => {
                                                'value' => {
                                                    'type'  => 'array',
                                                    'items' => {
                                                        'anyOf' => [
                                                            {
                                                                'allOf' => [
                                                                    {
                                                                        '$ref' =>
                                                                          '../../schemas/common.yaml#/$defs/ResourceDateTime'
                                                                    },
                                                                    {
                                                                        '$ref' =>
                                                                          '../../schemas/common.yaml#/$defs/ResourceIdentifier'
                                                                    },
                                                                    {
                                                                        '$ref' => '../../schemas/common.yaml#/$defs/ResourceAuthors'
                                                                    },
                                                                    {
                                                                        'type'       => 'object',
                                                                        'properties' => {
                                                                            'id'    => $id_schema,
                                                                            'value' =>
                                                                              { '$ref' => "#/components/schemas/$get_schema_name" }
                                                                        }
                                                                    }
                                                                ]
                                                            },
                                                            { '$ref' => '../../schemas/common.yaml#/$defs/ErrorMessage' }
                                                        ]
                                                    }
                                                }
                                            }
                                        }
                                    ]
                                }
                            }
                        }
                    },
                    '400' => {
                        'description' => 'Invalid ID supplied'
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    '404' => {
                        'description' => 'Entry not found'
                    },
                    'default' => $defaultResponse
                },
                'parameters' => [
                    {
                        'name'        => 'id',
                        'in'          => 'query',
                        'style'       => 'form',
                        'explode'     => \0,
                        'description' => 'ID of entry that needs to be fetched',
                        'required'    => \1,
                        'schema'      => {
                            'type'  => 'array',
                            'items' => $id_schema
                        }
                    }
                ]
            };
            $actions->{get}->{tags} = [$tag] if defined($tag) && length($tag);
        }

        if ( !$schema->{readOnly} ) {
            $actions->{'delete'} = {
                'operationId' => "delete${entry_id}Batch",
                'summary'     => "Deletes a bunch of $entries_id by IDs",
                'description' => "Deletes a set of $entries_id",
                'responses'   => {
                    '200' => {
                        'description' => 'Batch status',
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'type'  => 'array',
                                    'items' => {
                                        'anyOf' => [
                                            { '$ref' => '../../schemas/common.yaml#/$defs/SuccessMessage' },
                                            { '$ref' => '../../schemas/common.yaml#/$defs/ErrorMessage' }
                                        ]
                                    }
                                }
                            }
                        }
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    'default' => $defaultResponse
                },
                'parameters' => [
                    {
                        'name'        => 'id',
                        'in'          => 'query',
                        'style'       => 'form',
                        'explode'     => \0,
                        'description' => 'ID of entry that needs to be deleted',
                        'required'    => \1,
                        'schema'      => {
                            'type'  => 'array',
                            'items' => $id_schema
                        }
                    }
                ]
            };
            $actions->{delete}->{tags} = [$tag] if defined($tag) && length($tag);
        }

        $res->{paths}->{"/$id:batch"} = $actions;

        my @tag_names = sort { $a cmp $b } keys %tags;
        if ( scalar(@tag_names) ) {
            $res->{tags} = [];
            foreach my $tag (@tag_names) {
                push @{ $res->{tags} }, { name => $tag, description => $tags{$tag} };
            }
        }
    }
    elsif ( $id =~ /scalars$/ ) {
        foreach my $sn ( keys %{ $schema->{properties} } ) {
            my $scalar = $schema->{properties}->{$sn};

            # вычисляем разрешение для свойства
            my ( $readAllowed, $writeAllowed, $createAllowed ) = getPropertyPermissions($scalar);

            delete $scalar->{'readAllowed'};
            delete $scalar->{'writeAllowed'};
            delete $scalar->{'createAllowed'};

            # ставим флаги readOnly и writeOnly
            if ( $readAllowed && !$writeAllowed ) {
                $scalar->{readOnly} = JSON::true;
            }
            elsif ( !$readAllowed && $writeAllowed ) {
                $scalar->{writeOnly} = JSON::true;
            }

            $res->{components}->{schemas}->{$sn} = $scalar;

            my $actions = {};

            $actions->{get} = {
                'operationId' => "get" . ucfirst $sn,
                'description' => "Returns the value of scalar $sn",
                'summary'     => 'Returns the value',
                'responses'   => {
                    '200' => {
                        'description' => "Value of scalar $sn",
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'type'       => 'object',
                                    'properties' => {
                                        'value' => {
                                            '$ref' => "#/components/schemas/$sn"
                                        }
                                    }
                                }
                            }
                        }
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    'default' => $defaultResponse
                }
              }
              if $readAllowed;

            $actions->{put} = {
                'operationId' => "set" . ucfirst $sn,
                'description' => "Sets the value of scalar $sn",
                'summary'     => 'Sets the value',
                'requestBody' => {
                    'required' => \1,
                    'content'  => {
                        'application/json' => {
                            'schema' => {
                                'type'       => 'object',
                                'properties' => {
                                    'value' => {
                                        '$ref' => "#/components/schemas/$sn"
                                    }
                                }
                            }
                        }
                    }
                },
                'responses' => {
                    '200' => {
                        'description' => "New value of scalar $sn",
                        'content'     => {
                            'application/json' => {
                                'schema' => {
                                    'type'       => 'object',
                                    'properties' => {
                                        'value' => {
                                            '$ref' => "#/components/schemas/$sn"
                                        }
                                    }
                                }
                            }
                        }
                    },
                    '403' => {
                        'description' => 'Forbidden'
                    },
                    'default' => $defaultResponse
                }
              }
              if ($writeAllowed);

            $res->{paths}->{"/$sn"} = $actions;
        }
    }
    else {
    }
}

# чистим схемы от наших личных конструктов
foreach my $schema ( values %{ $res->{components}->{schemas} } ) {
    delete $schema->{'$id'};
    delete $schema->{'$schema'};
    delete $schema->{'auditor'};
    delete $schema->{'confirmation'};
    delete $schema->{'list'};
    delete $schema->{'order'};
    delete $schema->{'uniqueKeys'};
    delete $schema->{'scope'};
    delete $schema->{'scopes'};
    delete $schema->{'memOnly'};
    delete $schema->{'readOnly'};
    delete $schema->{'units'};
    delete $schema->{'widget'};
    delete $schema->{'init'};
    delete $schema->{'class'};
    delete $schema->{'class2'};
    delete $schema->{'idType'};
    delete $schema->{'help'};

    if ( exists( $schema->{properties} ) ) {
        foreach my $prop ( values %{ $schema->{properties} } ) {
            delete $prop->{'help'};
            delete $prop->{'hide'};
            delete $prop->{'widget'};
            delete $prop->{'class'};
            delete $prop->{'class2'};
            delete $prop->{'subid'};
            delete $prop->{'memOnly'};
            delete $prop->{'init'};
            delete $prop->{'createOnly'};
            delete $prop->{'readAllowed'};
            delete $prop->{'writeAllowed'};
            delete $prop->{'createAllowed'};

            my @vendor_props = ('units');
            foreach my $vp (@vendor_props) {
                if ( exists( $prop->{$vp} ) ) {
                    $prop->{"x-$vp"} = $prop->{$vp} if !exists( $prop->{"x-$vp"} );
                    delete $prop->{$vp};
                }
            }

            foreach my $ppn ( keys %$prop ) {
                delete $prop->{$ppn} if $ppn =~ /data\-/;
            }

            if ( exists( $prop->{items} ) ) {
                delete $prop->{items}->{class};
                delete $prop->{items}->{class2};
            }
        }
    }
}

my $json = JSON->new->allow_nonref;

if ( length($output_file) ) {
    open( my $fh, '>:encoding(UTF-8)', $output_file ) or die "Can't open > $output_file: $!";
    print $fh $json->pretty->canonical->encode($res);
    close($fh);
}
else {
    # уведомляем поток вывода что будем выводить utf-8 последовательности
    binmode( STDOUT, ":utf8" );

    print $json->pretty->canonical->encode($res);
}

# returns tripple (readAllowed, writeAllowed, createAllowed)
sub getPropertyPermissions {
    my $prop = shift;

    return ( 1, 1, 1 )
      if ( !exists( $prop->{readAllowed} ) && !exists( $prop->{writeAllowed} ) && !exists( $prop->{createAllowed} ) );
    my ( $readAllowed, $writeAllowed, $createAllowed ) = ( 0, 0, 0 );

    if ( $prop->{readAllowed} ) {
        $readAllowed = 1;
    }

    if ( $prop->{writeAllowed} ) {
        $writeAllowed = 1;
    }

    if ( $prop->{createAllowed} ) {
        $createAllowed = 1;
    }

    return ( $readAllowed, $writeAllowed, $createAllowed );
}
