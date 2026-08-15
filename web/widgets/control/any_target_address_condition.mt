<%
  use SOMI::Widgets::Util;

  my ($page, $widget) = @_;

  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $readonly = $widget->readonly ? 1 : 0;
  my $required = $widget->wparams->param('required') ? 1 : 0;

  my @device_list;
  if (!$readonly) {
    my %reg;

    my ($data, $msg) = $page->config->get_table('aeRemoteTable');
    $data = [] unless defined($data);

    foreach my $entry (@{$data}) {
        my ( $id, $s ) = ($entry->{ id }, $entry->{ value });
        my $addr = $s->{address};
        $reg{$addr} = 1;
    }

    ($data, $msg) = $page->config->get_table('hl7RemoteTable');
    $data = [] unless defined($data);

    foreach my $entry (@{$data}) {
        my ( $id, $s ) = ($entry->{ id }, $entry->{ value });
        my $addr = $s->{address};
        $reg{$addr} = 1;
    }

    @device_list = sort { $a cmp $b } keys %reg;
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
      profiles: [ "rsp_cond.any", "rsp_cond.anydicom", "rsp_cond.anydicomnet", "rsp_cond.anydicomweb",
        "rsp_cond.dicom", "rsp_cond.dicoms", "rsp_cond.dicomweb", "rsp_cond.dicomwebs", "rsp_cond.s3", "rsp_cond.file",
        "rsp_cond.anyhl7net", "rsp_cond.hl7", "rsp_cond.hl7s" ],

      required: <%= $required %>, readonly: <%= $readonly %>
    });

  somi.controls.add(ctrl_id, controller);
</script>
