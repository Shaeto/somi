<%
  use SOMI::Dicom::Address;
  use SOMI::Utils::Interface;
  use SOMI::Widgets::Util;

  my ($page, $widget) = @_;

  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $readonly = $widget->readonly ? 1 : 0;
  my $required = $widget->wparams->param('required') ? 1 : 0;

  my $consts = '';
  $consts .= ' disabled' if $readonly;
  $consts .= ' required' if $required;

  my (@interfaces_list, @registered_list);
  if (!$readonly) {
    my ($data, $msg) = $page->config->get_table('aeLocalTable');
    $data = [] unless defined($data);

    my (%bind, %reg);
    foreach my $entry (@{$data}) {
        my ( $id, $s ) = ($entry->{ id }, $entry->{ value });
        my $value = $s->{'address'};
        $reg{$value} = SOMI::Dicom::Address->new($value) unless exists($reg{$value});
    }

    my $interfaces = SOMI::Utils::Interface::list_network_interfaces();
    if ( $interfaces->[0] eq '200' ) {
      for my $if ( @{ $interfaces->[2] } ) {
        next unless ( exists( $if->{addr} ) && length( $if->{addr} ) ) || ( exists( $if->{addr6} ) && length( $if->{addr6} ) );
        my $name = $if->{dev};
        $name .= ' ' . $if->{addr}         if exists( $if->{addr} );
        $name .= ' [' . $if->{addr6} . ']' if exists( $if->{addr6} );

        $bind{$if->{addr}} = 1;
      }
    }

    @interfaces_list = sort { $a cmp $b } keys %bind;
    @registered_list = sort { $a cmp $b } keys %reg;
  }
%>
<div class="input-group mb-3" id="<%= $ctrl_id %>">
</div>
<script type="module">
  import { SomiUIAddress } from "<%= $widget->import_uri('js/address.mjs') %>";

  const ctrl_id = "<%= $ctrl_id %>";

  const dict_addresses = {
    interfaces: <%= SOMI::Widgets::Util::perl_to_js \@interfaces_list %>,
    registered: <%= SOMI::Widgets::Util::perl_to_js \@registered_list %>
  };

  const controller = new SomiUIAddress(ctrl_id, dict_addresses,
    {
      profiles: [ "local.dicom", "local.dicoms" ],
      required: <%= $required %>,
      readonly: <%= $readonly %>
    });

  somi.controls.add(ctrl_id, controller);
</script>
