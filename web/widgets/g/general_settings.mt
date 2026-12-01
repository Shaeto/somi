<%
# создание шаблона для шаблона для формы управления общими настройками
use Mojo::Util qw(xml_escape);
use SOMI::Scope;
use SOMI::Widgets::Util;
use POSIX qw(strftime);
use genutils;
my ($schema) = @_;

# инициализируем инструменты
my $gt = genutils->new;
%><%%
# Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>] из widgets/g/general_settings.mt
# и схемы <%= $schema->{ '$id' } %>
# любые изменения внесенные в данный файл будут потеряны

 use SOMI::Widgets::Util;

 my ($page, $widget) = @_;
 my $baseId = $widget->id;
 my $formId = $baseId . '-form';
 my @scalars;

 # группировка полей одного типа цветом левого бордюра
 my $prev_group;
 my $group_ui_props = {};
 my @group_colors = ('primary', 'secondary');
 my ($group_color, $group_num, $elem_num) = (0, 1, 1);
%%>
%% my $start_group = begin
%%   my $name = shift;
%%   if (!defined($prev_group) || $prev_group ne $name) {
%%      $group_ui_props->{ $name } = {} unless exists($group_ui_props->{ $name });
%%      if (exists($group_ui_props->{ $name }->{ color })) {
%%        $group_color = $group_ui_props->{ $name }->{ color };
%%      } else {
%%        $group_ui_props->{ $name }->{ color } = $group_color;
%%        $group_color = ($group_color + 1) % scalar(@group_colors);
%%      }
%%      if (defined($prev_group)) {
</div></div>
%%      }
%%      $elem_num = 1;
%%      $prev_group = $name;
<div class="d-flex flex-nowrap">
 <div class="flex-shrink-0 border-end border-4 border-<%%= $group_colors[$group_color] %> fs-2 text-body-tertiary pe-1 text-end" style="width: 3ch;"><%%= $group_num++ %></div>
 <div class="flex-grow-1 ps-2 w-100" style="min-width: 0;">
%%   }
%% end
%% my $end_group = begin
%%   if (defined($prev_group)) {
</div></div>
%%   }
%% end
<%
  my $properties = $schema->{order};
  if (!defined($properties)) {
    my @props;
    foreach my $sn ( keys %{ $schema->{properties} } ) {
      my $scalar = $schema->{properties}->{$sn};
      my $xgroup = $schema->{properties}->{'x-group'} // '';
      my $scope = SOMI::Scope->new($scalar->{scope} // 'somi');
      $scope = SOMI::Scope->new('somi') unless defined($scope);
      push @props, [$xgroup, $scope, $sn];
    }
    # на выходе список имен скаляров сортированный по зонам доступа и именам
    $properties = [ map { $_->[2] } sort { $a->[0] cmp $b->[0] || ($a->[1]->cmp($b->[1])) || ($a->[2] cmp $b->[2]) } @props ];
  }
%>
<form id="<%%= $formId %>">
<div class="d-flex flex-column gap-3">
<div class="d-flex flex-nowrap">
 <div class="flex-shrink-0 fs-2 pe-1 text-end" style="width: 3ch;"></div>
 <div class="flex-grow-1 ps-2 w-100" style="min-width: 0;">
{{somi.widgets.control.form.submit><%%= $page->widgets->make_wparams([ form => $formId, 'no-reload' => 1, exit => 1 ]) %>}}
 </div>
</div>
<%
  my $row_num = 0;
  foreach my $sn ( @$properties ) {
    my $scalar = $schema->{properties}->{$sn};
    next if $scalar->{ hide };
    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $scalar );
    next unless $writeAllowed;

    my $wt = $scalar->{ title } || $sn;
    my $desc = $scalar->{ description } // '';
    my $units = $scalar->{ units } // '';
    my $format = $scalar->{ format } // '';
    my $help = $scalar->{ help } // '';
    my $req_info = 0 ? '&nbsp;<span class="text-info-emphasis">*</span>' : '';

    my $def_value = $gt->viewPropertyDefault($scalar);
%>
<%%
  if ($page->user->roles->canWrite('<%= $scalar->{ scope } // 'somi' %>')) {
    my ($value, $cond) = $page->config->get_scalar('<%= $sn %>');
    if ( defined($value) ) {
      my $title = $page->locale_messages->gettext(<%= SOMI::Widgets::Util::escape_perl_string($wt) %>);
      my $scalar_ui_props = { name => '<%= $sn %>', title => $title, type => '<%== $scalar->{ type } %>' };
% if (length($units)) {
      $scalar_ui_props->{ units } = '<%== $units %>';
% }
      push @scalars, $scalar_ui_props;
%%>
 <%%= $start_group->('<%= $scalar->{ 'x-group' } %>') %>
 <div class="row mb-3 gx-0">
  <label for="<%%= $baseId %>.<%= $sn %>" class="col-sm-3 col-form-label<%= ($row_num % 2) ? ' bg-body-tertiary' : '' %>"><%%== $title %><%= $req_info %></label>
  <div class="col-sm-9">
<%
    my $add_attributes = [];
    foreach my $attr (keys %{$scalar}) {
      if (index($attr, 'data-') == 0) {
        push @$add_attributes, ($attr, $scalar->{ $attr });
      }
    }
    if (exists($scalar->{ minimum }) || exists($scalar->{ maximum })) {
      if (exists($scalar->{ minimum })) {
        push @$add_attributes, ('min',  $scalar->{ minimum });
      }
      if (exists($scalar->{ maximum })) {
        push @$add_attributes, ('max', $scalar->{ maximum });
      }
    } else {
      if (exists($scalar->{ minLength })) {
        push @$add_attributes, ('minlength', $scalar->{ minLength });
      }
      if (exists($scalar->{ maxLength })) {
        push @$add_attributes, ('maxlength', $scalar->{ maxLength });
      }
    }

    if (exists($scalar->{ pattern })) {
      push @$add_attributes, ('pattern', $scalar->{ pattern });
    }
    if (exists($scalar->{ widget })) {
      my $add_params = '';
      for (my $i = 0; $i < scalar(@$add_attributes); $i+=2) {
        $add_params .= ', ';
        $add_params .= '\'' . $add_attributes->[$i] . '\' => \'' . xml_escape($add_attributes->[$i+1]) . '\'';
      }

      $add_params .= ', readonly => 1' unless $writeAllowed;
      $add_params .= ', help => \'{=!' . xml_escape($help) . '!=}\'' if length($help);
%>{{<%= $scalar->{ widget } %>><%%= $page->widgets->make_wparams( [ id => "$baseId.<%= $sn %>", dataid => $baseId, name => '<%= $sn %>', label => $title<%= $add_params %> ] ) %>}}
<%
    } else {
      my $add_params = '';
      for (my $i = 0; $i < scalar(@$add_attributes); $i+=2) {
        $add_params .= ' ';
        $add_params .= $add_attributes->[$i] . '="' . xml_escape($add_attributes->[$i+1]) . '"';
      }
      $add_params .= ' type="password"' if $format eq 'password';
      $add_params .= ' disabled' unless $writeAllowed;
%>
  <input class="form-control" id="<%%= $baseId %>.<%= $sn %>" name="<%= $sn %>"<%= $add_params %> value="">
%     if (length($help)) {
  <small id="<%= $sn %>HelpBlock" class="form-text text-muted"><%== $help %></small>
%     }
%   }
  </div>
%  if (defined($desc) && length($desc)) {
 <div class="col-sm-3"></div>
 <div class="col-sm-9">
  <div id="<%%= $baseId %>.<%= $sn %>Help" class="form-text"><%= $gt->hloc($desc) %></div>
%  }
%  if ((defined($def_value) && length($def_value)) || (defined($units) && length($units))) {
  <div id="<%%= $baseId %>.<%= $sn %>Defaults" class="form-text">
%  if ((defined($def_value) && length($def_value))) {
{=!by default!=}: [<%= $def_value %>]
%  }
%  if ((defined($units) && length($units))) {
{=!units!=}: {=!<%== $units %>!=}
%  }
  </div>
%  }
 </div></div>
%% }
%% }
%   $row_num++;
% }
 <%%= $end_group->() %>
</div>
</form>
<script type="module">
  import { Controller as GeneralSettingsController } from "<%%= $widget->import_uri('js/control.mjs') %>";

  const base_id = "<%%= $baseId %>";
  const form_id = "<%%= $formId %>";

  const control = new GeneralSettingsController(
    base_id,
    <%%= SOMI::Widgets::Util::perl_to_js \@scalars %>
  );
  // somi.controls.add(base_id, control);
  somi.stash.add(form_id, control);
</script>
