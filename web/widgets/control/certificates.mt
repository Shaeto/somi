% my ($page, $widget, $selection_mode) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
<div class="accordion" id="<%= $ctrl_id %>.parent"<%= $widget->readonly ? ' disabled' : '' %>>
  <div class="accordion-item">
    <h2 class="accordion-header" id="<%= $ctrl_id %>.headingOne">
      <button class="accordion-button collapsed" type="button" data-bs-toggle="collapse" data-bs-target="#<%= $ctrl_id %>.collapseOne" aria-expanded="false" aria-controls="<%= $ctrl_id %>.collapseOne">
        <div id="<%= $widget->id . '.view' %>"></div>
      </button>
    </h2>
    <div id="<%= $ctrl_id %>.collapseOne" class="accordion-collapse collapse" aria-labelledby="<%= $ctrl_id %>.headingOne" data-bs-parent="#<%= $ctrl_id %>.parent">
      <div class="accordion-body">
        <div id="<%= $widget->id . '.tree' %>" class="list-group">
        </div>
      </div>
    </div>
  </div>
</div>
<script type="module">
  import { SomiUICertificates } from "<%= $widget->import_uri('js/certificates.mjs') %>";

  // регистрируем экземпляр управляющего класса в приложении
  somi.controls.add( '<%= $ctrl_id %>',
    new SomiUICertificates({}, "<%= $widget->id . '.view' %>", "<%= $widget->id . '.tree' %>",
    {
        selection_mode: "<%= $selection_mode // 'client' %>",
        readonly: <%= $widget->readonly ? 1 : 0 %>
    })
  );
</script>
