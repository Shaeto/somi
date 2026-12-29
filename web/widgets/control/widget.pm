package SOMI::Widgets::Controls;

# это нужно для использования __SUB__
use v5.16;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Const;
use SOMI::Utils::Units;

use Math::BigInt;

my $use_checkbox_boolean = 1;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

sub schemas {
    my $self = shift;

    return $self->{ _cache_schemas } if exists($self->{ _cache_schemas });

    require SOMI::Web::Schemas;

    my $schemas = SOMI::Web::Schemas->new($self->inherit_params);
    $self->{ _cache_schemas } = $schemas;

    return $schemas;
}

# базовый метод отображающий стандартный <select/>
sub _draw_select {
    my $self = shift;
    my $page = shift;
    my $list = shift;

    return $self->template('select.mt')->process( $page, $self, $list );
}

# базовый метод отображающий checkbox
sub _draw_checkbox {
    my $self = shift;
    my $page = shift;

    return $self->template('checkbox.mt')->process( $page, $self );
}

# метод отображающий комбинацию <select> + <input>
# требует @assets/js/controls.js
sub _draw_select_input {
    my $self = shift;
    my $page = shift;
    my $list = shift;

    return $self->template('select_input.mt')->process( $page, $self, $list );
}

# метод отображающий стандартный <input>
sub _draw_input {
    my $self  = shift;
    my $page  = shift;
    my $value = shift;

    return $self->template('input.mt')->process( $page, $self, $value );
}

# метод отрисовки управляющего компонента boolean
sub draw_bool {
    my $self = shift;
    my $page = shift;

    if ($use_checkbox_boolean) {
        return $self->_draw_checkbox($page);
    }

    return $self->_draw_select( $page, [ true => '{=!Yes!=}', false => '{=!No!=}' ] );
}

# метод отрисовки элемента выбора языка интерфейса
sub draw_locale {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select( $page,
        [ 'default' => '{=!Default language!=}', 'ru_RU' => '{=!Russian!=}', 'en_EN' => '{=!English!=}' ] );
}

# метод отрисовки вывода содержимого скаляра свойств
sub draw_scalar_output {
    my $self = shift;
    my $page = shift;

    return $self->template('scalar.mt')->process( $page, $self );
}

# метод отрисовки элемента выбора режима проверки сертификата
sub draw_tls_verification {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'ignoreCertificate'  => '{=!Ignore certificate!=}',
            'checkCertificate'   => '{=!Check the certificate if presented!=}',
            'requireCertificate' => '{=!Require a trusted valid certificate!=}'
        ]
    );
}

# метод отрисовки элемента выбора профиля TLS
sub draw_tls_profile {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'NONE'                 => '{=!None!=}',
            'BASIC'                => '{=!Basic!=}',
            'AES'                  => '{=!AES!=}',
            'BCP-195'              => '{=!BCP 195!=}',
            'BCP-195-ND'           => '{=!Non-Downgrading BCP 195!=}',
            'BCP-195-EXT'          => '{=!Extended BCP 195!=}',
            'BCP-195-RFC-8996'     => '{=!BCP 195 RFC 8996!=}',
            'BCP-195-RFC-8996-MOD' => '{=!Modified BCP 195 RFC 8996!=}'
        ]
    );
}

# метод отрисовки элемента выбора режима соединения
sub draw_conn_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'nonsecure' => '{=!Not secure!=}',
            'secure'    => '{=!Secure (TLS)!=}'
        ]
    );
}

# метод отрисовки элемента выбора максимального количества параллельных соединений
sub draw_max_connections {
    my $self = shift;
    my $page = shift;

    my @list = map { ( $_, $_ == -1 ? '{=!No limit!=}' : $_ ) } ( -1, 1 .. 100 );

    return $self->_draw_select( $page, \@list );
}

# метод отрисовки элемента выбора хранилища
sub draw_storage_select {
    my $self = shift;
    my $page = shift;

    my ( $data, $msg ) = $page->config->get_table('storageTable');
    $data = [] unless defined($data);

    my $list = [];

    foreach my $entry ( @{$data} ) {
        my ( $id, $s ) = ( $entry->{id}, $entry->{value} );
        my $name = $s->{'name'};
        my $path = $s->{'path'};
        my $desc = "$name = [" . ( length($path) ? $path : SOMI::Const::STORAGES_PATH . "/$name" ) . ']';
        push @$list, ( $name, $desc );
    }

    return $self->_draw_select( $page, $list );
}

# метод отрисовки элемента просмотра базового пути в файловой системе до хранилища
sub draw_storage_path {
    my $self = shift;
    my $page = shift;

    require Mojo::Template;

    my $mt = Mojo::Template->new;
    return $mt->render( <<'EOF', $page, $self );
% my ($page, $widget) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
% my $view_id = $ctrl_id . '.view';
% my $dataid = $widget->wparams->param('dataid') // '';
<input type="hidden" <%= $widget->html_attrs %>>
<input type="text" class="form-control" id="<%= $view_id %>" aria-label="<%== $ctrl_label %>" disabled>
% if (length($dataid)) {
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  // subscribe for data load event
  somi.stash.subscribe('value', (id, data) => {
    // is this the entry you are looking for?
    if (id === '<%= $dataid %>') {
      let path = data.rec['<$= $ctrl_id %>'];
      if (path === undefined || path.length == 0) {
        path = '<%= SOMI::Const::STORAGES_PATH %>/' + data.rec.name;
      }
      document.getElementById('<%= $view_id %>').value = path;
    }
  });
</script>
% }
EOF
}

# метод отрисовки элемента просмотра базового пути в файловой системе до медицинских данных в хранилище
sub draw_storage_path_dataset {
    my $self = shift;
    my $page = shift;

    require Mojo::Template;

    my $mt = Mojo::Template->new;
    return $mt->render( <<'EOF', $page, $self );
% my ($page, $widget) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
% my $view_id = $ctrl_id . '.view';
% my $dataid = $widget->wparams->param('dataid') // '';
<input type="hidden" <%= $widget->html_attrs %>>
<input type="text" class="form-control" id="<%= $view_id %>" aria-label="<%== $ctrl_label %>" disabled>
% if (length($dataid)) {
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  // subscribe for data load event
  somi.stash.subscribe('value', (id, data) => {
    // is this the entry you are looking for?
    if (id === '<%= $dataid %>') {
      let path = data.rec['<$= $ctrl_id %>'];
      if (path === undefined || path.length == 0) {
        path = data.rec.path;
        if (path === undefined || path.length == 0) {
          path = '<%= SOMI::Const::STORAGES_PATH %>/' + data.rec.name;
        }
        path = path + '/studiesh';
      }
      document.getElementById('<%= $view_id %>').value = path;
    }
  });
</script>
% }
EOF
}

# метод отрисовки элемента просмотра базового пути в файловой системе до мета данных в хранилище
sub draw_storage_path_metadata {
    my $self = shift;
    my $page = shift;

    require Mojo::Template;

    my $mt = Mojo::Template->new;
    return $mt->render( <<'EOF', $page, $self );
% my ($page, $widget) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
% my $view_id = $ctrl_id . '.view';
% my $dataid = $widget->wparams->param('dataid') // '';
<input type="hidden" <%= $widget->html_attrs %>>
<input type="text" class="form-control" id="<%= $view_id %>" aria-label="<%== $ctrl_label %>" disabled>
% if (length($dataid)) {
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  // subscribe for data load event
  somi.stash.subscribe('value', (id, data) => {
    // is this the entry you are looking for?
    if (id === '<%= $dataid %>') {
      let path = data.rec['<$= $ctrl_id %>'];
      if (path === undefined || path.length == 0) {
        path = data.rec.path;
        if (path === undefined || path.length == 0) {
          path = '<%= SOMI::Const::STORAGES_PATH %>/' + data.rec.name;
        }
        path = path + '/studiesh';
      }
      document.getElementById('<%= $view_id %>').value = path;
    }
  });
</script>
% }
EOF
}

# метод отрисовки элемента выбора типа хранилища
sub draw_storage_type {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'standard' => '{=!Standard!=}',
            'vna'      => '{=!VNA!=}'
        ]
    );
}

# метод отрисовки элемента установки квоты на количество исследований
sub draw_storage_study_quota {
    my $self = shift;
    my $page = shift;

    my $list = [
        '0' => '{=!No quota!=}',
        ( map { ( $_ * 10,  $_ * 10 ) } ( 1 .. 9 ) ),
        ( map { ( $_ * 100, $_ * 100 ) } ( 1 .. 10 ) )
    ];

    return $self->_draw_select_input( $page, $list );
}

# метод отрисовки элемента установки квоты на объем данных исследований
sub draw_storage_size_quota {
    my $self = shift;
    my $page = shift;

    my $mb = Math::BigInt->new( 1 * 1024 * 1024 );

    my $list = [
        '0' => '{=!No quota!=}',
        ( map { ( $mb * 100 * $_, ( $_ * 100 ) . ' MB' ) } ( 1 .. 9 ) ),
        ( map { ( $mb * 1024 * $_, "$_ GB" ) } ( 1 .. 9 ) ),
        ( map { ( $mb * 10 * 1024 * $_, ( $_ * 10 ) . ' GB' ) } ( 1 .. 9 ) ),
        ( map { ( $mb * 100 * 1024 * $_, ( $_ * 100 ) . ' GB' ) } ( 1 .. 9 ) ),
        ( map { ( $mb * 1024 * 1024 * $_, "$_ TB" ) } ( 1 .. 9 ) )
    ];

    return $self->_draw_select_input( $page, $list );
}

# метод отрисовки элемента выбора поведения хранилища в отношении для неотправленных исследований
sub draw_storage_unrouted {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'default' => '{=!Standard auto remove!=}',
            'vna'     => '{=!Put on hold!=}'
        ]
    );
}

# метод отрисовки элемента выбора периода жизни DICOM исследования в хранилище
sub draw_storage_study_retention {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '0' => '{=!No max life time!=}',
            ( map { ( 3600 * $_,            SOMI::Utils::Units::formatHour( $_, $loc ) ) } ( 1 .. 23 ) ),
            ( map { ( 24 * 3600 * $_,       SOMI::Utils::Units::formatDay( $_, $loc ) ) } ( 1 .. 6 ) ),
            ( map { ( 7 * 24 * 3600 * $_,   SOMI::Utils::Units::formatWeek( $_, $loc ) ) } ( 1 .. 4 ) ),
            ( map { ( 30 * 24 * 3600 * $_,  SOMI::Utils::Units::formatMonth( $_, $loc ) ) } ( 1 .. 11 ) ),
            ( map { ( 365 * 24 * 3600 * $_, SOMI::Utils::Units::formatYear( $_, $loc ) ) } ( 1 .. 10 ) ),
        ]
    );
}

# метод отрисовки элемента выбора периода жизни HL7 сообщения в хранилище
sub draw_storage_hl7_retention {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '0' => '{=!No max life time!=}',
            ( map { ( 3600 * $_,           SOMI::Utils::Units::formatHour( $_, $loc ) ) } ( 1 .. 23 ) ),
            ( map { ( 24 * 3600 * $_,      SOMI::Utils::Units::formatDay( $_, $loc ) ) } ( 1 .. 6 ) ),
            ( map { ( 7 * 24 * 3600 * $_,  SOMI::Utils::Units::formatWeek( $_, $loc ) ) } ( 1 .. 4 ) ),
            ( map { ( 30 * 24 * 3600 * $_, SOMI::Utils::Units::formatMonth( $_, $loc ) ) } ( 1 .. 12 ) )
        ]
    );
}

# метод отрисовки элемента выбора периода жизни заказа в хранилище
sub draw_storage_order_retention {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '0' => '{=!No max life time!=}',
            ( map { ( 3600 * $_,           SOMI::Utils::Units::formatHour( $_, $loc ) ) } ( 1 .. 23 ) ),
            ( map { ( 24 * 3600 * $_,      SOMI::Utils::Units::formatDay( $_, $loc ) ) } ( 1 .. 6 ) ),
            ( map { ( 7 * 24 * 3600 * $_,  SOMI::Utils::Units::formatWeek( $_, $loc ) ) } ( 1 .. 4 ) ),
            ( map { ( 30 * 24 * 3600 * $_, SOMI::Utils::Units::formatMonth( $_, $loc ) ) } ( 1 .. 12 ) )
        ]
    );
}

# метод отрисовки элемента выбора сетевого интерфейса для привязки
sub draw_interface_binding {
    my $self = shift;
    my $page = shift;

    my $list = [ '*' => '{=!all interfaces!=}' ];

    require SOMI::Utils::Interface;

    my $interfaces = SOMI::Utils::Interface::list_network_interfaces();
    if ( $interfaces->[0] eq '200' ) {
        for my $if ( @{ $interfaces->[2] } ) {
            next unless ( exists( $if->{addr} ) && length( $if->{addr} ) ) || ( exists( $if->{addr6} ) && length( $if->{addr6} ) );
            my $name = $if->{dev};
            $name .= ' ' . $if->{addr}         if exists( $if->{addr} );
            $name .= ' [' . $if->{addr6} . ']' if exists( $if->{addr6} );

            push @$list, ( $if->{addr}, $name );
        }
    }

    return $self->_draw_select( $page, $list );
}

# метод отрисовки элемента выбора алгоритмов шифрования
sub draw_tls_ciphers {
    my $self = shift;
    my $page = shift;

    return $self->template('cipher_suites.mt')->process( $page, $self );
}

# метод отрисовки элемента выбора уровня разговорчивости логов
sub draw_log_level {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'default'       => '{=!Default!=}',
            'none'          => '{=!None!=}',
            'error'         => '{=!Error!=}',
            'warning'       => '{=!Warning!=}',
            'notification'  => '{=!Notification!=}',
            'informational' => '{=!Informational!=}',
            'debug'         => '{=!Debug!=}'
        ]
    );
}

# метод отрисовки элемента выбора базового уровня разговорчивости логов
sub draw_log_level_no_def {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'none'          => '{=!None!=}',
            'error'         => '{=!Error!=}',
            'warning'       => '{=!Warning!=}',
            'notification'  => '{=!Notification!=}',
            'informational' => '{=!Informational!=}',
            'debug'         => '{=!Debug!=}'
        ]
    );
}

# метод отрисовки элемента выбора уровня фильтрации сообщений журналов по важности
sub draw_log_filter_level {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'audit'         => '{=!Audit!=}',
            'error'         => '{=!Error!=}',
            'warning'       => '{=!Warning!=}',
            'notification'  => '{=!Notification!=}',
            'informational' => '{=!Informational!=}',
            'debug'         => '{=!Debug!=}'
        ]
    );
}

# метод отрисовки элемента выбора триггера установки статуса полноты исследования
sub draw_study_complete_trigger {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '-1' => '{=!Disabled!=}',
            '-3' => '{=!On first storage commitment request!=}',
            '-2' => '{=!On MPPS request!=}',
            '0'  => '{=!Immediately after last C-STORE request completion!=}',
            '1'  => '{=!In 1 second after last C-STORE request completion!=}',
            ( map { ( "$_",     SOMI::Utils::Units::formatTime( $_,       $loc, { add_in => 1 } ) ) } ( 2 .. 9 ) ),
            ( map { ( 5 * $_,   SOMI::Utils::Units::formatTime( 5 * $_,   $loc, { add_in => 1 } ) ) } ( 2 .. 6 ) ),
            ( map { ( 10 * $_,  SOMI::Utils::Units::formatTime( 10 * $_,  $loc, { add_in => 1 } ) ) } ( 4 .. 12 ) ),
            ( map { ( 60 * $_,  SOMI::Utils::Units::formatTime( 60 * $_,  $loc, { add_in => 1 } ) ) } ( 3 .. 30 ) ),
            ( map { ( 300 * $_, SOMI::Utils::Units::formatTime( 300 * $_, $loc, { add_in => 1 } ) ) } ( 7 .. 12 ) )
        ]
    );
}

# метод отрисовки выбор режима работы сервиса MPPS
sub draw_scp_mpps_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'disabled' => '{=!Disable MPPS SCP!=}',
            'ignore'   => '{=!Ignore MPPS requests!=}',
            'process'  => '{=!Process MPPS requests!=}'
        ]
    );
}

# метод отрисовки выбор режима работы сервиса Commitment
sub draw_scp_commit_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'disabled' => '{=!Disable storage commitment SCP!=}',
            'sync'     => '{=!Sync storage commitment (in same association)!=}',
            'async'    => '{=!Async storage commitment (in separate association)!=}'
        ]
    );
}

# метод отрисовки выбор режима работы клиента Commitment
sub draw_scu_commit_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'disabled'          => '{=!Disable storage commitment SCU!=}',
            'commitImmediately' => '{=!Commit immediately after c-store was finished!=}',
            'commitOnComplete'  => '{=!Wait for study "complete" status then commit!=}'
        ]
    );
}

# метод отрисовки выбор режима работы клиента MPPS
sub draw_scu_mpps_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'disabled'     => '{=!Never!=}',
            'onlycomplete' => '{=!Study COMPLETE!=}',
            'allevents'    => '{=!All events!=}'
        ]
    );
}

# метод отрисовки выбор режима работы регистратора новых устройств
sub draw_scp_register_device {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'rumAeOnly'    => '{=!If AE is unknown!=}',
            'rumAeAndAddr' => '{=!If AE and host address is unknown!=}',
            'rumDisabled'  => '{=!No!=}'
        ]
    );
}

# метод отрисовки элемента выбора размера DICOM PDU
sub draw_scp_pdu_size {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select( $page,
        [ ( map { ( $_ * 4096, $_ * 4096 ) } ( 1 .. 4 ) ), ( map { ( $_ * 16384, $_ * 16384 ) } ( 2 .. 8 ) ) ] );
}

sub draw_dicom_scp_tcp_timeout {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '0' => '{=!Default!=}',
            ( map { ( "$_",     SOMI::Utils::Units::formatTime( $_,       $loc ) ) } ( 2 .. 9 ) ),
            ( map { ( 5 * $_,   SOMI::Utils::Units::formatTime( 5 * $_,   $loc ) ) } ( 2 .. 6 ) ),
            ( map { ( 10 * $_,  SOMI::Utils::Units::formatTime( 10 * $_,  $loc ) ) } ( 4 .. 12 ) ),
            ( map { ( 60 * $_,  SOMI::Utils::Units::formatTime( 60 * $_,  $loc ) ) } ( 3 .. 30 ) ),
            ( map { ( 300 * $_, SOMI::Utils::Units::formatTime( 300 * $_, $loc ) ) } ( 7 .. 12 ) )
        ]
    );
}

sub draw_hl7_scp_tcp_timeout {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '0' => '{=!Default!=}',
            ( map { ( "$_",     SOMI::Utils::Units::formatTime( $_,       $loc ) ) } ( 1 .. 9 ) ),
            ( map { ( 5 * $_,   SOMI::Utils::Units::formatTime( 5 * $_,   $loc ) ) } ( 2 .. 6 ) ),
            ( map { ( 10 * $_,  SOMI::Utils::Units::formatTime( 10 * $_,  $loc ) ) } ( 4 .. 12 ) ),
            ( map { ( 60 * $_,  SOMI::Utils::Units::formatTime( 60 * $_,  $loc ) ) } ( 3 .. 30 ) ),
            ( map { ( 300 * $_, SOMI::Utils::Units::formatTime( 300 * $_, $loc ) ) } ( 7 .. 12 ) )
        ]
    );
}

sub draw_hl7_scu_retry_interval {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '0' => '{=!No limit!=}',
            ( map { ( "$_",     SOMI::Utils::Units::formatTime( $_,       $loc ) ) } ( 1 .. 9 ) ),
            ( map { ( 5 * $_,   SOMI::Utils::Units::formatTime( 5 * $_,   $loc ) ) } ( 2 .. 6 ) ),
            ( map { ( 10 * $_,  SOMI::Utils::Units::formatTime( 10 * $_,  $loc ) ) } ( 4 .. 12 ) ),
            ( map { ( 60 * $_,  SOMI::Utils::Units::formatTime( 60 * $_,  $loc ) ) } ( 3 .. 30 ) ),
            ( map { ( 300 * $_, SOMI::Utils::Units::formatTime( 300 * $_, $loc ) ) } ( 7 .. 12 ) )
        ]
    );
}

sub draw_hl7_scu_retry_maxcount {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            '0' => '{=!No limit!=}',
            ( map { ( "$_",     $_ ) } ( 1 .. 9 ) ),
            ( map { ( 5 * $_,   5 * $_ ) } ( 2 .. 5 ) ),
            ( map { ( 10 * $_,  10 * $_ ) } ( 3 .. 9 ) ),
            ( map { ( 100 * $_, 100 * $_ ) } ( 1 .. 3 ) )
        ]
    );
}

# отрисовка элемента выбора символьного набора из поддерживаемых стандартом DICOM
sub draw_scp_dicom_charset {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            ''           => '{=!Default character set (ASCII)!=}',
            'ISO_IR 100' => '{=!ISO_IR 100 [ISO-8859-1]  Latin alphabet No. 1!=}',
            'ISO_IR 101' => '{=!ISO_IR 101 [ISO-8859-2]  Latin alphabet No. 2!=}',
            'ISO_IR 109' => '{=!ISO_IR 109 [ISO-8859-3]  Latin alphabet No. 3!=}',
            'ISO_IR 110' => '{=!ISO_IR 110 [ISO-8859-4]  Latin alphabet No. 4!=}',
            'ISO_IR 144' => '{=!ISO_IR 144 [ISO-8859-5]  Cyrillic!=}',
            'ISO_IR 127' => '{=!ISO_IR 127 [ISO-8859-6]  Arabic!=}',
            'ISO_IR 126' => '{=!ISO_IR 126 [ISO-8859-7]  Greek!=}',
            'ISO_IR 138' => '{=!ISO_IR 138 [ISO-8859-8]  Hebrew!=}',
            'ISO_IR 148' => '{=!ISO_IR 148 [ISO-8859-9]  Latin alphabet No. 5!=}',
            'ISO_IR 203' => '{=!ISO_IR 203 [ISO-8859-15] Latin alphabet No. 9!=}',
            'ISO_IR 13'  => '{=!JIS_X0201 Japanese!=}',
            'ISO_IR 166' => '{=!ISO-IR-166 Thai!=}',
            'ISO_IR 192' => '{=!Unicode in UTF-8 (multi-byte)!=}'
        ]
    );
}

# отрисовка элемента выбора символьного набора из поддерживаемых стандартом HL7
sub draw_scp_hl7_charset {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            ''               => '{=!Default character set (ASCII)!=}',
            '8859/1'         => '{=!ISO_IR 100 [ISO-8859-1]  Latin alphabet No. 1!=}',
            '8859/2'         => '{=!ISO_IR 101 [ISO-8859-2]  Latin alphabet No. 2!=}',
            '8859/3'         => '{=!ISO_IR 109 [ISO-8859-3]  Latin alphabet No. 3!=}',
            '8859/4'         => '{=!ISO_IR 110 [ISO-8859-4]  Latin alphabet No. 4!=}',
            '8859/5'         => '{=!ISO_IR 144 [ISO-8859-5]  Cyrillic!=}',
            '8859/6'         => '{=!ISO_IR 127 [ISO-8859-6]  Arabic!=}',
            '8859/7'         => '{=!ISO_IR 126 [ISO-8859-7]  Greek!=}',
            '8859/8'         => '{=!ISO_IR 138 [ISO-8859-8]  Hebrew!=}',
            '8859/9'         => '{=!ISO_IR 148 [ISO-8859-9]  Latin alphabet No. 5!=}',
            '8859/15'        => '{=!ISO_IR 203 [ISO-8859-15] Latin alphabet No. 9!=}',
            'BIG-5'          => '{=!Taiwanese Character Set (BIG-5)!=}',
            'CNS 11643-1992' => '{=!Taiwanese Character Set (CNS 11643-1992)!=}',
            'GB 18030-2000'  => '{=!Chinese Character Set (GB 18030-2000)!=}',
            'ISO IR14'       => '{=!Information Exchange (one byte)(JIS X 0201-1976)!=}',
            'ISO IR159'      => '{=!Japanese Graphic Character set for information interchange (JIS X 0212-1990)!=}',
            'ISO IR87'       => '{=!Japanese Graphic Character set for information interchange (JIS X 0208-1990)!=}',
            'KS X 1001'      => '{=!Korean Character Set (KS X 1001)!=}',
            'UNICODE'        => '{=!Character standard from ISO/IEC 10646-1-1993[5] (deprecated)!=}',
            'UNICODE UTF-16' => '{=!UCS Transformation Format, 16-bit form!=}',
            'UNICODE UTF-32' => '{=!UCS Transformation Format, 32-bit form!=}',
            'UNICODE UTF-8'  => '{=!UCS Transformation Format, 8-bit form!=}'
        ]
    );
}

# отрисовка элемента выбора клиентского сертификата
sub draw_certs_client {
    my $self = shift;
    my $page = shift;

    $self->template('certificates.mt')->process( $page, $self, 'client' );
}

# отрисовка элемента выбора списка доверенных сертификатов
sub draw_certs_trusted {
    my $self = shift;
    my $page = shift;

    $self->template('certificates.mt')->process( $page, $self, 'trusted' );
}

# отрисовка набора стандартных элементов управления формой с отправкой данных
sub draw_form_submit {
    my $self = shift;
    my $page = shift;

    $self->template('form_submit.mt')->process( $page, $self );
}

# отрисовка набора стандартных элементов управления формой просмотра данных
sub draw_form_view {
    my $self = shift;
    my $page = shift;

    $self->template('form_view.mt')->process( $page, $self );
}

# отрисовка выбора режима установки параметров ассоциации при C-STORE
sub draw_assoc_cstore_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select( $page, [ default => '{=!Use general setting!=}', once => '{=!Negotiate association only once!=}', renegotiate => '{=!Renegotiate association for new classes or transfer syntaxes!=}' ] );
}

sub draw_assoc_cstore_mode_no_def {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select( $page, [ once => '{=!Negotiate association only once!=}', renegotiate => '{=!Renegotiate association for new classes or transfer syntaxes!=}' ] );
}

# отрисовка выбора периодичности проверки связи с удаленным устройством
sub draw_scu_check_time {
    my $self = shift;
    my $page = shift;

    my $loc = $page->locale_messages;
    return $self->_draw_select(
        $page,
        [
            '0' => '{=!Disabled!=}',
            ( map { ( 10 * $_,   SOMI::Utils::Units::formatTime( 10 * $_,   $loc ) ) } ( 3 .. 6 ) ),
            ( map { ( 60 * $_,   SOMI::Utils::Units::formatTime( 60 * $_,   $loc ) ) } ( 2 .. 30 ) ),
            ( map { ( 300 * $_,  SOMI::Utils::Units::formatTime( 300 * $_,  $loc ) ) } ( 7 .. 11 ) ),
            ( map { ( 3600 * $_, SOMI::Utils::Units::formatTime( 3600 * $_, $loc ) ) } ( 1 .. 24 ) )
        ]
    );
}

# отрисовка выбора типа удаленного устройства
sub draw_scu_type {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'dicom'    => '{=!DICOM Standard!=}',
            'gch'      => '{=!Google Cloud Healthcare!=}',
            'dcse'     => '{=!Google Cloud Storage!=}',
            's3'       => '{=!Amazon S3!=}',
            'yandex'   => '{=!Yandex Storage!=}',
            'dicomweb' => '{=!DICOM Web API!=}',
            'fs'       => '{=!File System!=}'
        ]
    );
}

# отрисовка строки ввода имени AE удаленного устройства с возможностью выбора из списка уже известных
sub draw_dicom_scu_ae_selinput {
    my $self = shift;
    my $page = shift;

    my $list = [ '*' => '{=!any AE!=}', '@' => '{=!any registered!=}' ];

    my ( $data, $msg ) = $page->config->get_table('aeRemoteTable');

    if ( defined($data) ) {
        my %h;
        foreach my $entry ( @{$data} ) {
            my ( $id, $v ) = ( $entry->{id}, $entry->{value} );
            $h{ $v->{aeRemoteAETitle} } = 1;
        }
        my @titles = keys %h;

        push @$list, ( '-----', '' ) if scalar(@titles);
        push @$list, ( map { ( $_, $_ ) } sort { $a cmp $b } @titles );
    }
    return $self->_draw_select_input( $page, $list );
}

# отрисовка строки ввода сетевого имени удаленного устройства с возможностью выбора из списка уже известных
sub draw_dicom_scu_host_selinput {
    my $self = shift;
    my $page = shift;

    my $list =
      [ '*' => '{=!any address!=}', '@' => '{=!any registered!=}', '0.0.0.0/0' => '{=!any IPv4!=}', '::/0' => '{=!any IPv6!=}' ];

    my ( $data, $msg ) = $page->config->get_table('aeRemoteTable');

    if ( defined($data) ) {
        my %h;
        foreach my $entry ( @{$data} ) {
            my ( $id, $v ) = ( $entry->{id}, $entry->{value} );
            $h{ $v->{aeRemoteHost} } = 1;
        }
        my @titles = keys %h;

        push @$list, ( '-----', '' ) if scalar(@titles);
        push @$list, ( map { ( $_, $_ ) } sort { $a cmp $b } @titles );
    }
    return $self->_draw_select_input( $page, $list );
}

# отрисовка строки ввода имени AE локального сервиса с возможностью выбора из списка уже известных
sub draw_dicom_scp_ae_selinput {
    my $self = shift;
    my $page = shift;

    my $list = [ '*' => '{=!any AE!=}' ];

    my ( $data, $msg ) = $page->config->get_table('aeLocalTable');

    if ( defined($data) ) {
        my %h;
        foreach my $entry ( @{$data} ) {
            my ( $id, $v ) = ( $entry->{id}, $entry->{value} );
            $h{ $v->{aeLocalAETitle} } = 1;
        }
        my @titles = keys %h;

        push @$list, ( '-----', '' ) if scalar(@titles);
        push @$list, ( map { ( $_, $_ ) } sort { $a cmp $b } @titles );
    }
    return $self->_draw_select_input( $page, $list );
}

# отрисовка строки ввода TCP порта локального сервиса с возможностью выбора из списка уже известных
sub draw_dicom_scp_port_selinput {
    my $self = shift;
    my $page = shift;

    my $list = [ '-1' => '{=!any port!=}' ];

    my ( $data, $msg ) = $page->config->get_table('aeLocalTable');

    if ( defined($data) ) {
        my %h;
        foreach my $entry ( @{$data} ) {
            my ( $id, $v ) = ( $entry->{id}, $entry->{value} );
            $h{ $v->{aeLocalPort} } = 1;
        }
        my @titles = keys %h;

        push @$list, ( '-----', '' ) if scalar(@titles);
        push @$list, ( map { ( $_, $_ ) } sort { $a cmp $b } @titles );
    }
    return $self->_draw_select_input( $page, $list );
}

# отрисовка выбора режима доступа удаленных DICOM устройств к локальным сервисам
sub draw_dicom_scp_acl_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'noAccess'  => '{=!no access!=}',
            'readOnly'  => '{=!read only - C-Find/C-Move/C-Get!=}',
            'writeOnly' => '{=!write only - C-Store/N-Set requests!=}',
            'readWrite' => '{=!read and write - all types of requests are allowed!=}'
        ]
    );
}

# отрисовка строки ввода сетевого имени удаленного HL7 устройства с возможностью выбора из списка уже известных
sub draw_hl7_scu_host_selinput {
    my $self = shift;
    my $page = shift;

    my $list =
      [ '*' => '{=!any address!=}', '@' => '{=!any registered!=}', '0.0.0.0/0' => '{=!any IPv4!=}', '::/0' => '{=!any IPv6!=}' ];

    my ( $data, $msg ) = $page->config->get_table('hl7RemoteTable');

    if ( defined($data) ) {
        my %h;
        foreach my $entry ( @{$data} ) {
            my ( $id, $v ) = ( $entry->{id}, $entry->{value} );
            $h{ $v->{hl7RemoteHost} } = 1;
        }
        my @titles = keys %h;

        push @$list, ( '-----', '' ) if scalar(@titles);
        push @$list, ( map { ( $_, $_ ) } sort { $a cmp $b } @titles );
    }
    return $self->_draw_select_input( $page, $list );
}

# отрисовка строки ввода TCP порта локального HL7 сервиса с возможностью выбора из списка уже известных
sub draw_hl7_scp_port_selinput {
    my $self = shift;
    my $page = shift;

    my $list = [ '-1' => '{=!any port!=}' ];

    my ( $data, $msg ) = $page->config->get_table('hl7ServiceTable');

    if ( defined($data) ) {
        my %h;
        foreach my $entry ( @{$data} ) {
            my ( $id, $v ) = ( $entry->{id}, $entry->{value} );
            $h{ $v->{hl7servPort} } = 1;
        }
        my @titles = keys %h;

        push @$list, ( '-----', '' ) if scalar(@titles);
        push @$list, ( map { ( $_, $_ ) } sort { $a cmp $b } @titles );
    }
    return $self->_draw_select_input( $page, $list );
}

# отрисовка выбора режима доступа удаленных HL7 устройств к локальным сервисам
sub draw_hl7_scp_acl_mode {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'noAccess'  => '{=!no access!=}',
            'readOnly'  => '{=!read only - queries!=}',
            'writeOnly' => '{=!write only - store new messages!=}',
            'readWrite' => '{=!read and write - all types of requests are allowed!=}'
        ]
    );
}

# отрисовка выбора разрешенных областей доступа
sub draw_roles {
    my $self = shift;
    my $page = shift;

    $self->template('roles.mt')->process( $page, $self );
}

# отрисовка элемента редактирования поля списка аккаунтов
sub draw_accounts {
    my $self = shift;
    my $page = shift;

    # подгружаем дополнительную информацию
    my ( $data, $msg ) = $page->config->get_table('userAccountTable');
    $data = [] unless defined($data);

    my $accounts = {};

    foreach my $entry ( @{$data} ) {
        my ( $id, $u ) = ( $entry->{id}, $entry->{value} );
        my $uid = "$u->{'uid'}";
        $accounts->{$uid} = { type => 'user', source => "$u->{'idp'}", id => "$u->{'name'}", name => "$u->{'fullname'}" };
    }

    ( $data, $msg ) = $page->config->get_table('clientAccountTable');
    $data = [] unless defined($data);

    foreach my $entry ( @{$data} ) {
        my ( $id, $u ) = ( $entry->{id}, $entry->{value} );
        my $uid = "$u->{'uid'}";
        $accounts->{$uid} = { type => 'client', source => '', id => "$u->{'id'}", name => $uid };
    }

    $self->template('accounts.mt')->process( $page, $self, $accounts );
}

# отрисовка элемента редактирования секретной фразы oauth клиента
sub draw_client_secret {
    my $self = shift;
    my $page = shift;

    return $self->template('client_secret.mt')->process( $page, $self );
}

# отрисовка элемента редактирования конфигурации абстрактных синтаксисов DICOM SCP
sub draw_dicom_scp_syntaxes {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_syntaxes.mt')->process( $page, $self, 'scp' );
}

# отрисовка элемента редактирования поля формы хранящего конфигурацию абстрактных синтаксисов DICOM SCP
sub draw_form_input_dicom_scp_syntaxes {
    my $self = shift;
    my $page = shift;

    return $self->template('form_input_dicom_syntaxes.mt')->process( $page, $self, 'scp' );
}

# отрисовка элемента редактирования конфигурации абстрактных синтаксисов DICOM SCU
sub draw_dicom_scu_syntaxes {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_syntaxes.mt')->process( $page, $self, 'scu' );
}

# отрисовка элемента редактирования поля формы хранящего конфигурацию абстрактных синтаксисов DICOM SCU
sub draw_form_input_dicom_scu_syntaxes {
    my $self = shift;
    my $page = shift;

    return $self->template('form_input_dicom_syntaxes.mt')->process( $page, $self, 'scu' );
}

# отрисовка элемента редактирования адреса локального DICOM сервиса
sub draw_dicom_local_address {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_local_address.mt')->process( $page, $self );
}

# отрисовка элемента указателя на адреса локальных DICOM сервисов
sub draw_dicom_local_address_selector {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_local_address_selector.mt')->process( $page, $self );
}

# отрисовка элемента условия на адресам локальных DICOM сервисов
sub draw_dicom_local_address_condition {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_local_address_condition.mt')->process( $page, $self );
}

# отрисовка элемента редактирования адреса удалённого DICOM сервиса
sub draw_dicom_remote_address {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_remote_address.mt')->process( $page, $self );
}

# отрисовка элемента указателя на адреса удалённых DICOM сервисов
sub draw_dicom_remote_address_selector {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_remote_address_selector.mt')->process( $page, $self );
}

# отрисовка элемента указателя на список адресов удалённых DICOM сервисов
sub draw_dicom_remote_addresses_selector {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_remote_addresses_selector.mt')->process( $page, $self );
}

# отрисовка элемента условия на адресам удалённых DICOM устройств
sub draw_dicom_remote_address_condition {
    my $self = shift;
    my $page = shift;

    return $self->template('dicom_remote_address_condition.mt')->process( $page, $self );
}

# отрисовка элемента редактирования адреса локального HL7 сервиса
sub draw_hl7_local_address {
    my $self = shift;
    my $page = shift;

    return $self->template('hl7_local_address.mt')->process( $page, $self );
}

# отрисовка элемента указателя на адреса локальных HL7 сервисов
sub draw_hl7_local_address_selector {
    my $self = shift;
    my $page = shift;

    return $self->template('hl7_local_address_selector.mt')->process( $page, $self );
}

# отрисовка элемента условия на адресам локальных HL7 сервисов
sub draw_hl7_local_address_condition {
    my $self = shift;
    my $page = shift;

    return $self->template('hl7_local_address_condition.mt')->process( $page, $self );
}

# отрисовка элемента редактирования адреса удалённого HL7 сервиса
sub draw_hl7_remote_address {
    my $self = shift;
    my $page = shift;

    return $self->template('hl7_remote_address.mt')->process( $page, $self );
}

# отрисовка элемента указателя на адреса удалённых HL7 сервисов
sub draw_hl7_remote_address_selector {
    my $self = shift;
    my $page = shift;

    return $self->template('hl7_remote_address_selector.mt')->process( $page, $self );
}

# отрисовка элемента указателя на список адресов удалённых HL7 сервисов
sub draw_hl7_remote_addresses_selector {
    my $self = shift;
    my $page = shift;

    return $self->template('hl7_remote_addresses_selector.mt')->process( $page, $self );
}

# отрисовка элемента условия по адресам удалённых HL7 сервисов
sub draw_hl7_remote_address_condition {
    my $self = shift;
    my $page = shift;

    return $self->template('hl7_remote_address_condition.mt')->process( $page, $self );
}

# отрисовка элемента условия по адресам любых отправителей данных
sub draw_any_remote_address_condition {
    my $self = shift;
    my $page = shift;

    return $self->template('any_remote_address_condition.mt')->process( $page, $self );
}

# отрисовка элемента условия по адресам любых локальных получателей данных
sub draw_any_local_address_condition {
    my $self = shift;
    my $page = shift;

    return $self->template('any_local_address_condition.mt')->process( $page, $self );
}

# отрисовка элемента условия по адресам любых удаленных получателей данных
sub draw_any_target_address_condition {
    my $self = shift;
    my $page = shift;

    return $self->template('any_target_address_condition.mt')->process( $page, $self );
}

# отрисовка элемента редактирования набора меток (тэгов)
sub draw_tags {
    my $self = shift;
    my $page = shift;

    return $self->template('tags.mt')->process( $page, $self );
}

# отрисовка элемента редактирования приоритета исполнения задачи в очереди
sub draw_queue_task_priority {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            '0'  => '{=!Higest priority!=}',
            '10' => '10',
            '20' => '20',
            '30' => '30',
            '40' => '40',
            '50' => '{=!Normal priority!=}',
            '60' => '60',
            '70' => '70',
            '80' => '80',
            '90' => '90',
            '99' => '{=!Lowest priority!=}',
        ]
    );
}

# отрисовка элемента редактирования типа логики алгоритма DICOM раутинга
sub draw_dicom_route_type {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'rtStandard'     => '{=!Standard - send to all destinations!=}',
            'rtFailover'     => '{=!Failover - send to the first available destination at the moment!=}',
            'rtLoadBalancer' => '{=!Load balancing - distribute studies evenly among all recipients!=}'
        ]
    );
}

# отрисовка элемента редактирования типа предмета DICOM раутинга
sub draw_dicom_route_subject {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'rsubjImage'  => '{=!Object - send each object that meets the conditions!=}',
            'rsubjSeries' => '{=!Series - send a series if any object matches the conditions!=}',
            'rsubjStudy'  => '{=!Study - send a study if any object matches the conditions!=}'
        ]
    );
}

# отрисовка элемента редактирования конфигурации поведения маршрутизации дубликатов
sub draw_dicom_route_dups {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'disabled' => '{=!Do not send duplicates!=}',
            'onlydups' => '{=!Resend duplicates only!=}',
            'all'      => '{=!Resend the entire study!=}'
        ]
    );
}

# отрисовка элемента редактирования типа правила DICOM прокси
sub draw_dicom_proxy_type {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'ptQuery'      => "{=!DICOM C-FIND study/series/image!=}",
            'ptWorklist'   => "{=!DICOM C-FIND worklist!=}",
            'ptRetrieve'   => "{=!DICOM C-MOVE/C-GET!=}",
            'ptCommitment' => "{=!DICOM N-ACTION commitment!=}"
        ]
    );
}

# отрисовка элемента редактирования триггера запуска сборщика DICOM приоров
sub draw_dicom_priors_trigger {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'urn:somi:event:storage:dicom:study:new' => "{=!New study!=}",
            'urn:somi:schedule'                      => "{=!On schedule!=}"
        ]
    );
}

# отрисовка элемента редактирования типа применяемого запроса для сбора DICOM приоров
sub draw_dicom_priors_request_type {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'prtGetMove'  => "{=!DICOM C-GET or C-MOVE!=}",
            'prtGetOnly'  => "{=!DICOM C-GET!=}",
            'prtMoveOnly' => "{=!DICOM C-MOVE!=}"
        ]
    );
}

# отрисовка элемента редактирования текста языка описания условий
sub draw_conditions {
    my $self = shift;
    my $page = shift;

    return $self->template('conditions.mt')->process( $page, $self );
}

# отрисовка элемента редактирования текста языка сценариев действия
sub draw_actions {
    my $self = shift;
    my $page = shift;

    return $self->template('actions.mt')->process( $page, $self );
}

# отрисовка элемента выбора одного из стандартных событий СОМИ в качестве источника для статистики
sub draw_select_statistics_trigger {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'urn:somi:event:storage:dicom:object:new' => '{=!STORAGE :: new DICOM object received!=}',
            'urn:somi:event:storage:dicom:study:new'  => '{=!STORAGE :: new DICOM study registered!=}',
            'urn:somi:event:storage:dicom:object:dup' => '{=!STORAGE :: duplicate DICOM object received!=}',
            'urn:somi:event:storage:dicom:study:dup'  => '{=!STORAGE :: duplicate DICOM study received!=}',
            'urn:somi:event:storage:hl7:message:new'  => '{=!STORAGE :: new HL7 message received!=}',
            'urn:somi:event:router:dicom:object:sent' => '{=!ROUTER :: DICOM object sent!=}',
            'urn:somi:event:router:dicom:study:sent'  => '{=!ROUTER :: DICOM study sent!=}',
            'urn:somi:event:router:hl7:message:sent'  => '{=!ROUTER :: HL7 message sent!=}'
        ]
    );
}

# отрисовка элемента выбора одного из стандартных событий СОМИ в качестве источника для сценария автоматизации
sub draw_select_automation_trigger {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'urn:somi:dicom:storage:object'                  => '{=!Storage adds a DICOM object!=}',
            'urn:somi:dicom:net:scp:cstore:object'           => '{=!DICOM SCP C-STORE object!=}',
            'urn:somi:dicom:net:scu:cstore:object'           => '{=!DICOM SCU C-STORE object!=}',
            'urn:somi:dicom:net:scp:cfind:request'           => '{=!DICOM SCP C-FIND request!=}',
            'urn:somi:dicom:net:scp:cfind:response'          => '{=!DICOM SCP C-FIND response!=}',
            'urn:somi:dicom:net:scp:cfind:worklist:request'  => '{=!DICOM SCP C-FIND WORKLIST request!=}',
            'urn:somi:dicom:net:scp:cfind:worklist:response' => '{=!DICOM SCP C-FIND WORKLIST response!=}',
            'urn:somi:dicom:net:scp:cmove:request'           => '{=!DICOM SCP C-MOVE request!=}',
            'urn:somi:dicom:net:scp:cget:request'            => '{=!DICOM SCP C-GET request!=}',
            'urn:somi:dicom:net:scpscu:cmove:association'    => '{=!DICOM SCP/SCU C-MOVE association!=}',
            'urn:somi:hl7:net:scp:accept:message'            => '{=!HL7 SCP accept message!=}',
            'urn:somi:hl7:net:scp:accept:ack'                => '{=!HL7 SCP acknowledge message acceptance!=}',
            'urn:somi:hl7:net:scp:app:message'               => '{=!HL7 SCP process message!=}',
            'urn:somi:hl7:net:scp:app:ack'                   => '{=!HL7 SCP acknowledge message processing!=}',
            'urn:somi:hl7:net:scu:message'                   => '{=!HL7 SCU send message!=}',
            'urn:somi:web:api:automation:request'            => '{=!WEB API automation request!=}',
            'urn:somi:schedule'                              => '{=!On schedule!=}'
        ]
    );
}

# отрисовка элемента URI сертификата
sub draw_certificate_uri {
    my $self = shift;
    my $page = shift;

    return $self->template('certificate_uri.mt')->process( $page, $self );
}

# отрисовка элемента URI крипто ключа
sub draw_cryptokey_uri {
    my $self = shift;
    my $page = shift;

    return $self->template('cryptokey_uri.mt')->process( $page, $self );
}

# отрисовка элемента x509v3extensions URI сертификата
sub draw_certificate_x509v3extensions {
    my $self = shift;
    my $page = shift;

    require Mojo::Template;

    my $mt = Mojo::Template->new;
    return $mt->render( <<'EOF', $page, $self );
% my ($page, $widget) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
<textarea class="form-control" rows="10" <%= $widget->html_attrs %> aria-label="<%== $ctrl_label %>" disabled>
</textarea>
EOF
}

# отрисовка элемента редактирования политики пароля
sub draw_policy_password {
    my $self = shift;
    my $page = shift;

    return $self->_draw_select(
        $page,
        [
            'any'             => '{=!At least 4 any characters.!=}',
            'min8_1l_1n'      => '{=!Minimum 8 characters, at least one letter and one number!=}',
            'min8_1l_1n_1s'   => '{=!Minimum 8 characters, at least one letter, one number and one special character!=}',
            'min8_1ul_1ll_1n' => '{=!Minimum 8 characters, at least one uppercase letter, one lowercase letter and one number!=}',
            'min8_1ul_1ll_1n_1s' =>
'{=!Minimum eight characters, at least one uppercase letter, one lowercase letter, one number and one special character!=}',
        ]
    );
}

# отрисовка элемента отображения сообщения
sub draw_callout {
    my $self = shift;
    my $page = shift;

    my $style = $self->wparams->param('style') // 'info';
    my $id = $self->wparams->param('id') // 'login';

    require SOMI::Notice;

    my $str = SOMI::Notice->new->get($id, $page->lang) // '';

    return $self->template('callout.mt')->process( $page, $self, $str, $style );
}

1;
__END__

=head1 NAME
SOMI::Widgets::Controls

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
