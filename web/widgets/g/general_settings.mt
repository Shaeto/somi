<%
# создание шаблона для шаблона для формы управления общими настройками
use Mojo::Util qw(xml_escape);
use SOMI::Scope;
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
 my $baseId = $widget->id . '-form';
 my @scalars;
%%>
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
%><form id="<%%= $baseId %>"><%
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
      push @scalars, '<%= $sn %>';
%%>
 <div class="row mb-3">
  <label for="<%%= $baseId %>.<%= $sn %>" class="col-sm-4 col-form-label<%= ($row_num % 2) ? ' bg-body-tertiary' : '' %>">{=!<%== $wt %>!=}<%= $req_info %></label>
  <div class="col-sm-8">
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
%>{{<%= $scalar->{ widget } %>><%%= $page->widgets->make_wparams( [ id => "$baseId.<%= $sn %>", dataid => $baseId, name => '<%= $sn %>', label => '{=!<%== $wt %>!=}'<%= $add_params %> ] ) %>}}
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
 </div>
%% }
%% }
%   $row_num++;
% }
</form>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";

  // управляющий класс
  class ScalarsControl extends SomiUIControl {
    #scalars = [];
    constructor(scalars) {
      super();
      this.#scalars = scalars;
    }

    init() {
      // somi.controllers.call('somi.widgets.logs.list').subscribe({ onvalue: (data) => { this.loadTableData(data) } });
    }
  }

  const control = new ScalarsControl(
    <%%= SOMI::Widgets::Util::perl_to_js \@scalars %>
  );
  somi.controls.add('<%%= $baseId %>', control);
</script>
