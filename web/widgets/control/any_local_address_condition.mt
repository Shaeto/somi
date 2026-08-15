<%
  use SOMI::Address;
  use SOMI::Widgets::Util;

  my ($page, $widget) = @_;

  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $readonly = $widget->readonly ? 1 : 0;
  my $required = $widget->wparams->param('required') ? 1 : 0;

  my $consts = '';
  $consts .= ' disabled' if $readonly;
  $consts .= ' required' if $required;

  my (@registered_list);
  if (!$readonly) {
    my %reg;

    my ($data, $msg) = $page->config->get_table('aeLocalTable');
    $data = [] unless defined($data);

    foreach my $entry (@{$data}) {
        my ( $id, $s ) = ($entry->{ id }, $entry->{ value });
        my $value = $s->{'address'};
        $reg{$value} = SOMI::Address->new($value) unless exists($reg{$value});
    }

    ($data, $msg) = $page->config->get_table('hl7ServiceTable');
    $data = [] unless defined($data);

    foreach my $entry (@{$data}) {
        my ( $id, $s ) = ($entry->{ id }, $entry->{ value });
        my $value = $s->{'address'};
        $reg{$value} = SOMI::Address->new($value) unless exists($reg{$value});
    }

    @registered_list = sort { $a cmp $b } keys %reg;
  }
%>
<div class="input-group mb-3" id="<%= $ctrl_id %>">
</div>
<script type="module">
  import { SomiUIAddress } from "<%= $widget->import_uri('js/address.mjs') %>";

  const ctrl_id = "<%= $ctrl_id %>";

  const dict_addresses = {
    registered: <%= SOMI::Widgets::Util::perl_to_js \@registered_list %>
  };

  const controller = new SomiUIAddress(ctrl_id, dict_addresses,
    {
      profiles: [ "srv_cond.any", "srv_cond.anydicom", "srv_cond.anydicomnet", "srv_cond.anydicomweb",
                  "srv_cond.dicom", "srv_cond.dicoms", "srv_cond.dicomweb", "srv_cond.dicomwebs",
                  "srv_cond.anyhl7net", "srv_cond.hl7", "srv_cond.hl7s" ],
      required: <%= $required %>,
      readonly: <%= $readonly %>
    });

  somi.controls.add(ctrl_id, controller);
</script>
