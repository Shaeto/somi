package SOMI::CLI::Module::Identity;

use strict;
use warnings;

my $lex = [
    identity => [
        user => [
            print => {
                -handler => \&print_users
            },
            'add' => {
                -handler              => \&add_user,
                name                  => { -type => 'string', required => 1 },
                enabled               => { -type => 'boolean' },
                locale                => { -type => 'string' },
                fullname              => { -type => 'string' },
                email                 => { -type => 'string' },
                password              => { -type => 'string', required => 1 },
                'req-change-password' => { -type => 'boolean' }
            },
            'set' => {
                -handler              => \&update_user,
                id                    => { -type => 'string' },
                name                  => { -type => 'string' },
                enabled               => { -type => 'boolean' },
                locale                => { -type => 'string' },
                fullname              => { -type => 'string' },
                email                 => { -type => 'string' },
                password              => { -type => 'string' },
                'req-change-password' => { -type => 'boolean' }
            },
            'remove' => {
                -handler => \&remove_user,
                id       => { -type => 'string' },
                name     => { -type => 'string' }
            }
        ],
        group => [
            print => {
                -handler => \&print_groups
            },
            'add' => {
                -handler => \&add_group,
                name     => { -type => 'string', required => 1 },
                enabled  => { -type => 'boolean' },
                members  => { -format => 'string', -type => 'array' },
                roles    => { -format => 'string', -type => 'array' }
            },
            'set' => {
                -handler => \&update_group,
                id       => { -type => 'string' },
                name     => { -type => 'string' },
                enabled  => { -type => 'boolean' },
                members  => { -format => 'string', -type => 'array' },
                roles    => { -format => 'string', -type => 'array' }
            },
            'remove' => {
                -handler => \&remove_group,
                id       => { -type => 'string' },
                name     => { -type => 'string' }
            },
            member => [
                print => {
                    -handler     => \&print_group_members,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' }
                },
                'add' => {
                    -handler     => \&add_group_member,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' },
                    uid          => { -type => 'string' },
                    'user-name'  => { -type => 'string' }
                },
                'remove' => {
                    -handler     => \&remove_group_member,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' },
                    uid          => { -type => 'string' },
                    'user-name'  => { -type => 'string' }
                },
                'clear' => {
                    -handler     => \&clear_group_members,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' }
                }
            ],
            role => [
                print => {
                    -handler     => \&print_group_roles,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' }
                },
                'add' => {
                    -handler     => \&add_group_role,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' },
                    role         => { -type => 'string' },
                    roles        => { -format => 'string', -type => 'array' }
                },
                'remove' => {
                    -handler     => \&remove_group_role,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' },
                    role         => { -type => 'string' },
                    roles        => { -format => 'string', -type => 'array' }
                },
                'clear' => {
                    -handler     => \&clear_group_roles,
                    group        => { -type => 'string' },
                    'group-name' => { -type => 'string' }
                }
            ]
        ]
    ]
];

sub getlex {
    return $lex;
}

sub _get_user_id {
    my $cli  = shift;
    my $name = shift;

    my ( $id, $config ) = ( undef, $cli->config );

    my ( $users, $users_cond ) = $config->get_table('userAccountTable');
    $cli->warn("failed to load list of users : $users_cond") unless defined($users);
    if ( defined($users) ) {
        foreach (@$users) {
            if ( $name eq $_->{value}->{'name'} ) {
                $id = $_->{id};
                last;
            }
        }
    }

    return $id;
}

sub _get_user_uid {
    my $cli  = shift;
    my $name = shift;

    my ( $uid, $config ) = ( undef, $cli->config );

    my ( $users, $users_cond ) = $config->get_table('userAccountTable');
    $cli->warn("failed to load list of users : $users_cond") unless defined($users);
    if ( defined($users) ) {
        foreach (@$users) {
            if ( $name eq $_->{value}->{'name'} ) {
                $uid = $_->{value}->{'uid'};
                last;
            }
        }
    }

    return $uid;
}

sub _get_group_id {
    my $cli  = shift;
    my $name = shift;

    my ( $id, $config ) = ( undef, $cli->config );

    my ( $groups, $groups_cond ) = $config->get_table('groupAccessTable');
    $cli->warn("failed to load list of groups : $groups_cond") unless defined($groups);
    if ( defined($groups) ) {
        foreach (@$groups) {
            if ( $name eq $_->{value}->{'name'} ) {
                $id = $_->{id};
                last;
            }
        }
    }

    return $id;
}

sub add_user {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my $name = $params->{name} // '';
    if ( !length($name) ) {
        $cli->error('name parameter is empty');
        return (0, undef);
    }

    my $rec = { 'name' => $name };

    $rec->{'enabled'}               = ( $params->{enabled} ? \1 : \0 ) if exists( $params->{enabled} );
    $rec->{'locale'}                = $params->{locale}                if exists( $params->{locale} );
    $rec->{'fullname'}              = $params->{fullname}              if exists( $params->{fullname} );
    $rec->{'email'}                 = $params->{email}                 if exists( $params->{email} );
    $rec->{'password'}              = $params->{password}              if exists( $params->{password} );
    $rec->{'require-change-password'} = ( $params->{'req-change-password'} ? \1 : \0 )
      if exists( $params->{'req-change-password'} );

    my ( $new_rec, $cond ) = $config->add_record( 'userAccountTable', $rec );

    if ( !defined($new_rec) ) {
        $cli->error("failed to create new user: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub update_user {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $id, $name ) = ( $params->{id} // '', $params->{name} // '' );
    if ( !length($id) && length($name) ) {
        $id = _get_user_id( $cli, $name );
        if ( !defined($id) || !length($id) ) {
            $cli->error("unknown user $name");
            return (0, undef);
        }
    }

    if ( !length($id) ) {
        $cli->error('set correct id or name parameter');
        return (0, undef);
    }

    my $rec = {};

    $rec->{'enabled'}               = ( $params->{enabled} ? \1 : \0 ) if exists( $params->{enabled} );
    $rec->{'locale'}                = $params->{locale}                if exists( $params->{locale} );
    $rec->{'fullname'}              = $params->{fullname}              if exists( $params->{fullname} );
    $rec->{'email'}                 = $params->{email}                 if exists( $params->{email} );
    $rec->{'password'}              = $params->{password}              if exists( $params->{password} );
    $rec->{'require-change-password'} = ( $params->{'req-change-password'} ? \1 : \0 )
      if exists( $params->{'req-change-password'} );

    my ( $new_rec, $cond ) = $config->set_record( 'userAccountTable', $id, $rec );
    if ( !defined($new_rec) ) {
        $cli->error("failed to update user $id: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub remove_user {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $id, $name ) = ( $params->{id} // '', $params->{name} // '' );
    if ( !length($id) && length($name) ) {
        $id = _get_user_id( $cli, $name );
        if ( !defined($id) || !length($id) ) {
            $cli->error("unknown user $name");
            return (0, undef);
        }
    }

    if ( !length($id) ) {
        $cli->error('set correct id or name parameter');
        return (0, undef);
    }

    my ( $c_id, $cond ) = $config->delete_record( 'userAccountTable', $id );
    if ( !defined($c_id) ) {
        $cli->error("failed to remove user $id: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub add_group {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my $name = $params->{name} // '';
    if ( !length($name) ) {
        $cli->error('name parameter is empty');
        return (0, undef);
    }

    my $rec = { 'name' => $name };

    $rec->{'enabled'} = ( $params->{enabled} ? \1 : \0 ) if exists( $params->{enabled} );

    my $members = $params->{members} if exists( $params->{members} );
    if ( defined($members) && scalar(@$members) ) {
        my ( $users, $users_cond ) = $config->get_table('userAccountTable');
        $cli->warn("failed to load list of users : $users_cond") unless defined($users);
        for ( my $i = 0 ; $i < scalar(@$members) ; $i++ ) {
            my $m = $members->[$i];
            if ( defined($users) ) {
                foreach (@$users) {
                    if ( $m eq $_->{value}->{'name'} ) {
                        $m = $_->{value}->{'uid'};
                        $members->[$i] = $m;
                        last;
                    }
                }
            }
        }
    }
    $rec->{'members'} = $members if defined($members);

    $rec->{'roles'} = $params->{roles} if exists( $params->{roles} );

    my ( $new_rec, $cond ) = $config->add_record( 'groupAccessTable', $rec );

    if ( !defined($new_rec) ) {
        $cli->error("failed to create new group: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub update_group {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $id, $name ) = ( $params->{id} // '', $params->{name} // '' );
    if ( !length($id) && length($name) ) {
        $id = _get_group_id( $cli, $name );
        if ( !defined($id) || !length($id) ) {
            $cli->error("unknown group $name");
            return (0, undef);
        }
    }

    if ( !length($id) ) {
        $cli->error('set correct id or name parameter');
        return (0, undef);
    }

    my $rec = {};

    $rec->{'enabled'} = ( $params->{enabled} ? \1 : \0 ) if exists( $params->{enabled} );

    my $members = $params->{members} if exists( $params->{members} );
    if ( defined($members) && scalar(@$members) ) {
        my ( $users, $users_cond ) = $config->get_table('userAccountTable');
        $cli->warn("failed to load list of users : $users_cond") unless defined($users);
        for ( my $i = 0 ; $i < scalar(@$members) ; $i++ ) {
            my $m = $members->[$i];
            if ( defined($users) ) {
                foreach (@$users) {
                    if ( $m eq $_->{value}->{'name'} ) {
                        $m = $_->{value}->{'uid'};
                        $members->[$i] = $m;
                        last;
                    }
                }
            }
        }
    }
    $rec->{'members'} = $members if defined($members);

    $rec->{'roles'} = $params->{roles} if exists( $params->{roles} );

    my ( $new_rec, $cond ) = $config->set_record( 'groupAccessTable', $id, $rec );

    if ( !defined($new_rec) ) {
        $cli->error("failed to update group: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub remove_group {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $id, $name ) = ( $params->{id} // '', $params->{name} // '' );
    if ( !length($id) && length($name) ) {
        $id = _get_group_id( $cli, $name );
        if ( !defined($id) || !length($id) ) {
            $cli->error("unknown group $name");
            return (0, undef);
        }
    }

    if ( !length($id) ) {
        $cli->error('set correct id or name parameter');
        return (0, undef);
    }

    my ( $c_id, $cond ) = $config->delete_record( 'groupAccessTable', $id );
    if ( !defined($c_id) ) {
        $cli->error("failed to remove group $id: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub print_users {
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    # load current list of local users
    my ( $table, $cond ) = $config->get_table('userAccountTable');
    $cli->warn("failed to load local users: $cond") unless $table;

    return (1, $cli->print_table( $table, $defs ));
}

sub print_groups {
    my $cli    = shift;
    my $params = shift // {};
    my $defs   = shift // {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    # load current list of local users
    my ( $table, $cond ) = $config->get_table('groupAccessTable');
    $cli->warn("failed to load local users: $cond") unless $table;

    return (1, $cli->print_table( $table, $defs ));
}

sub print_group_members {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    # load list of users
    my ( $users, $users_cond ) = $config->get_table('userAccountTable');
    if ( !defined($users) ) {
        $cli->error("failed to load local users: $users_cond");
        return (0, undef);
    }

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my @data;
    my $members = $entry->{'members'};
    for ( my $i = 0 ; $i < scalar(@$members) ; $i++ ) {
        my $uid  = $members->[$i];
        my $name = $uid;
        my $type = '';

        if ( defined($users) ) {
            foreach (@$users) {
                if ( $_->{value}->{'uid'} eq $uid ) {
                    $name = $_->{value}->{'name'};
                    $type = 'user';
                    last;
                }
            }
        }

        push @data, { uid => $uid, name => $name, type => $type };
    }

    return (1, $cli->print_data( \@data, [ [ 'uid', 'uid' ], [ 'name', 'name' ], [ 'type', 'type' ] ] ));
}

sub print_group_roles {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my @data;
    foreach ( @{ $entry->{'roles'} } ) {
        push @data, { role => $_ };
    }

    return (1, $cli->print_data( \@data, [ [ 'role', 'role' ] ] ));
}

sub add_group_member {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    my ( $uid, $user_name ) = ( $params->{uid} // '', $params->{'user-name'} // '' );

    if ( length($uid) == 0 && length($user_name) ) {
        $uid = _get_user_uid( $cli, $user_name );
        if ( !defined($uid) || !length($uid) ) {
            $cli->error("unknown user $user_name");
            return (0, undef);
        }
    }

    if ( !length($uid) ) {
        $cli->error('set correct uid or user-name parameter');
        return (0, undef);
    }

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my $members = $entry->{'members'};
    for ( my $i = 0 ; $i < scalar(@$members) ; $i++ ) {
        my $member = $members->[$i];
        return (1, '') if $member eq $uid;
    }

    push @$members, $uid;

    my $rec = { 'members' => $members };

    my ( $new_rec, $cond ) = $config->set_record( 'groupAccessTable', $group, $rec );
    if ( !defined($new_rec) ) {
        $cli->error("failed to update group $group: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub remove_group_member {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    my ( $uid, $user_name ) = ( $params->{uid} // '', $params->{'user-name'} // '' );

    if ( length($uid) == 0 && length($user_name) ) {
        $uid = _get_user_uid( $cli, $user_name );
        if ( !defined($uid) || !length($uid) ) {
            $cli->error("unknown user $user_name");
            return (0, undef);
        }
    }

    if ( !length($uid) ) {
        $cli->error('set correct uid or user-name parameter');
        return (0, undef);
    }

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my $changed = 0;
    my $members = $entry->{'members'};
    for ( my $i = 0 ; $i < scalar(@$members) ; ) {
        my $member = $members->[$i];
        if ( $member eq $uid ) {
            splice( @$members, $i, 1 );
            $changed = 1;
            next;
        }
        $i++;
    }

    return (1, '') unless $changed;

    my $rec = { 'members' => $members };

    my ( $new_rec, $cond ) = $config->set_record( 'groupAccessTable', $group, $rec );
    if ( !defined($new_rec) ) {
        $cli->error("failed to update group $group: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub clear_group_members {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my $changed = 0;
    my $members = $entry->{'members'};
    if ( scalar(@$members) ) {
        $members = [];
        $changed = 1;
    }

    return (1, '') unless $changed;

    my $rec = { 'members' => $members };

    my ( $new_rec, $cond ) = $config->set_record( 'groupAccessTable', $group, $rec );
    if ( !defined($new_rec) ) {
        $cli->error("failed to update group $group: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub add_group_role {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    my ( $role, $roles ) = ( $params->{role} // '', $params->{roles} // [] );

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my $new_roles = {};
    $new_roles->{$role} = 1 if length($role);
    foreach (@$roles) {
        $new_roles->{$_} = 1 if length($_);
    }

    my $cur_roles = $entry->{'roles'};
    foreach (@$cur_roles) {
        $new_roles->{$_} = 1;
    }

    my $rec = { 'roles' => [ keys(%$new_roles) ] };

    my ( $new_rec, $cond ) = $config->set_record( 'groupAccessTable', $group, $rec );
    if ( !defined($new_rec) ) {
        $cli->error("failed to update group $group: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub remove_group_role {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    my ( $role, $roles ) = ( $params->{role} // '', $params->{roles} // [] );

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my $new_roles = {};
    my $cur_roles = $entry->{'roles'};
    foreach (@$cur_roles) {
        $new_roles->{$_} = 1;
    }

    delete $new_roles->{$role} if length($role);
    foreach (@$roles) {
        delete $new_roles->{$_} if length($_);
    }

    my $rec = { 'roles' => [ keys(%$new_roles) ] };

    my ( $new_rec, $cond ) = $config->set_record( 'groupAccessTable', $group, $rec );
    if ( !defined($new_rec) ) {
        $cli->error("failed to update group $group: $cond");
        return (0, undef);
    }

    return (1, '');
}

sub clear_group_roles {
    my $cli    = shift;
    my $params = shift || {};

    my $config = $cli->config;
    if ( !defined($config) ) {
        $cli->error('failed to connect to configuration');
        return (0, undef);
    }

    my ( $group, $group_name ) = ( $params->{group} // '', $params->{'group-name'} // '' );
    if ( !length($group) && length($group_name) ) {
        $group = _get_group_id( $cli, $group_name );
        if ( !defined($group) || !length($group) ) {
            $cli->error("unknown group $group_name");
            return (0, undef);
        }
    }

    if ( !length($group) ) {
        $cli->error('group parameter is empty');
        return (0, undef);
    }

    # get entry
    my ( $entry, $entry_cond ) = $config->get_record( 'groupAccessTable', $group );
    if ( !defined($entry) ) {
        $cli->error("failed to load group $group: $entry_cond");
        return (0, undef);
    }

    my $changed = 0;
    my $roles   = $entry->{'roles'};
    if ( scalar(@$roles) ) {
        $roles   = [];
        $changed = 1;
    }

    return (1, '') unless $changed;

    my $rec = { 'roles' => $roles };

    my ( $new_rec, $cond ) = $config->set_record( 'groupAccessTable', $group, $rec );
    if ( !defined($new_rec) ) {
        $cli->error("failed to update group $group: $cond");
        return (0, undef);
    }

    return (1, '');
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Identity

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
