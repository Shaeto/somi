% my ($schema) = @_;
% use POSIX qw(strftime);
package SOMI::Scopes::List;

# Этот файл был сгенерирован [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>] из шаблона schemas/g/ScopesList.pm.mt
# и схемы schemas/scopes.yaml
# рекомендуется вносить изменения через редактирование исходных данных

use strict;
use warnings;

use SOMI::Scopes;

# список свойств контекстов доступа

our $List = {
<%
  # формируем хэш таблицу свойств scopes
  my @scopes = sort { $a cmp $b } keys %$schema;
  for (my $i = 0; $i < scalar(@scopes); $i++) {
    my $scope = $scopes[$i];

    next if $scope =~ /^\./;

    my $def = $schema->{ $scope };%>
  SOMI::Scopes::<%= $def->{ name } %> => {
      name => '<%= $def->{ name } // '' %>',
      group => '<%= $def->{ group } // '' %>',
      description => '<%= $def->{ description } // '' %>'
  }<%= ((($i + 1) != scalar(@scopes)) ? ',' : '') %><%
  }
%>
};

# рекомендованная структура отображения списка областей
our $View = [
<%
  # формируем указание как выводить список ролей в UI
  # это будет двумерный массив, каждая строка [ <Имя группы>, <роль1>.... ]
  my $tree = {};

  # группируем
  while (my ($key, $value) = each %$schema) {
    next if $key =~ /^\./;

    $tree->{ $value->{ group } } = {} unless exists($tree->{ $value->{ group } });

    $tree->{ $value->{ group } }->{ $key } = 1;
  }

  my $view = {};

  # сортируем внутри групп
  while (my ($key, $value) = each %$tree) {
    $view->{ $key } = [ sort { $a cmp $b } keys %$value ];
  }

  my $order = $schema->{ '.order' } // [];

  # теперь самое интересное - сортируем используя внешнюю опорную таблицу из ".order"
  my @groups = sort {
    my ($ia, $ib) = (scalar(@$order), scalar(@$order));
    for (my $i = 0; $i < scalar(@$order); $i++) {
        if ($order->[$i] eq $a) {
            $ia = $i;
        } elsif ($order->[$i] eq $b) {
            $ib = $i;
        }
    }
    return $ia <=> $ib unless $ia == $ib;
    return $a cmp $b;
  } keys %$view;

  for (my $i = 0; $i < scalar(@groups); $i++) {
    my $group = $groups[$i];%>
  ['<%= $group %>'<%
    foreach my $s (@{$view->{ $group }}) {
%>, SOMI::Scopes::<%= $schema->{ $s }->{ name } %><%
    }
%>]<%= ((($i + 1) != scalar(@groups)) ? ',' : '') %><%
  }
%>
];

1;
