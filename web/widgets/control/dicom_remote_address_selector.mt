<%
  use SOMI::Widgets::Util;

  my ($page, $widget) = @_;

  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $readonly = $widget->readonly ? 1 : 0;
  my $required = $widget->wparams->param('required') ? 1 : 0;

  my @device_list;
  if (!$readonly) {
    my ($data, $msg) = $page->config->get_table('aeRemoteTable');
    $data = [] unless defined($data);

    my @list;

    foreach my $entry (@{$data}) {
        my ( $id, $s ) = ($entry->{ id }, $entry->{ value });
        my $addr = $s->{'address'};
        push @list, $addr;
    }
    @device_list = sort { $a cmp $b } @list;
  }
%>
<div class="input-group mb-3" id="<%= $ctrl_id %>">
</div>
<script type="module">
  import { SomiUIAddress } from "<%= $widget->import_uri('js/address.mjs') %>";

  const ctrl_id = "<%= $ctrl_id %>";

  const dict_addresses = {
    registered: <%= SOMI::Widgets::Util::perl_to_js \@device_list %>
  };

  const controller = new SomiUIAddress(ctrl_id, dict_addresses,
    {
      profiles: [ "selector.anydicom", "selector.anydicomnet", "selector.anydicomweb", "selector.dicom", "selector.dicoms", "selector.dicomweb", "selector.dicomwebs",
        "selector.s3", "selector.file" ],
      required: <%= $required %>, readonly: <%= $readonly %>
    });

  somi.controls.add(ctrl_id, controller);
</script>
