%# генерация класса для работы со структурой и данными записи таблицы
%use Mojo::Util qw(xml_escape);
%use POSIX qw(strftime);
%use genutils;
%my ($schema) = @_;
/* Этот файл сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>] из widgets/g/table_entry.mt
 * и схемы <%= $schema->{ '$id' } %>
 * любые внесенные изменения будут потеряны
 */
<%
  # инициализируем инструменты
  my $gt = genutils->new;

  # получаем название записи из идентификатора схемы
  my $table_id = $schema->{ '$id' };
  $table_id =~ s/^.*\/([^\/]+)$/$1/g;
  my $entry_id = $table_id =~ s/Table$/Entry/gr;

  my $props = $schema->{ properties };
  my $order = $schema->{ order };
  my $weight = {};

  # вычисляем индекс поля для сортировки
  foreach my $pn (keys %$props) {
    my $w = 0;

    if (defined($order)) {
      my $i = 0;
      for (; $i < scalar(@$order); $i++) {
        if ($order->[$i] eq $pn) {
          $w = $i + 1;
          last;
        }
      }
      $w = $i unless $w;
    }
    $w *= 1000 + ($props->{ $pn }->{ subid } // 0);
    $weight->{ $pn } = $w;
  }

  my @properties = sort { $weight->{ $a } <=> $weight->{ $b } } keys %$props;
%>
import { entry as <%= $entry_id %>Base } from "./entry.mjs";
import { SomiViewType, SomiViewUnit } from "#somi/view.mjs";

class <%= $entry_id %> extends <%= $entry_id %>Base {
  id;

  constructor(id, rec) {
    super(rec);

    if (id === undefined || id === null) {
      this.id = -1;
    } else {
      this.id = id;
    }
  }

  defaults() {
    this.rec = {
<%
  for (my $i = 0; $i <  scalar(@properties); $i++) {
    my $pn = $properties[$i];
    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
    next unless $writeAllowed || $createAllowed;
    my $pt = $gt->getPropertyType($props->{ $pn });
    my $def = $props->{ $pn }->{ default };
    if (defined($def)) {
      if ($pt eq 'string') {
        $def = "'$def'";
      } elsif ($pt eq 'boolean') {
        $def = $def ? 'true' : 'false';
      }
    } elsif ($pt eq 'object') {
      $def = "{}";
    } elsif ($pt eq 'array') {
      $def = "[]";
    } elsif ($pt eq 'string') {
      $def = "''";
    }

    if (defined($def)) {
%>      '<%= $pn %>': <%= $def . (($i == (scalar(@properties) - 1)) ? '' : ',') %>
%   }
% }
    };
  }

  permissions() {
    super.permissions();
<%
  for (my $i = 0; $i <  scalar(@properties); $i++) {
    my $pn = $properties[$i];
    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
    if ($readAllowed) {
%>    this.readAllowed("<%= $pn %>", true);
<%
    }
    if ($writeAllowed) {
%>    this.writeAllowed("<%= $pn %>", true);
<%
    }
    if ($createAllowed) {
%>    this.createAllowed("<%= $pn %>", true);
<%
    }
  }
%>
  }

% for (my $i = 0; $i < scalar(@properties); $i++) {
%   my $pn = $properties[$i];
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
%   next unless $writeAllowed || $createAllowed;
%   my $pt = $gt->getPropertyType($props->{ $pn });
  ['set_<%= $pn %>'](value) {
    if (value == null)
      return ;
%   if ($pt eq 'boolean') {
    if (typeof value === 'boolean') {
      this.rec['<%= $pn %>'] = value;
    } else {
      if ((typeof value === 'string') && value.length === 0 )
        return ;
      this.rec['<%= $pn %>'] = value == 'true' ? true : false;
    }
%   } elsif ($pt eq 'number') {
    if ((typeof value === 'string') && value.length === 0 )
      return ;
    this.rec['<%= $pn %>'] = Number(value);
%   } elsif ($pt eq 'integer') {
    if ((typeof value === 'string') && value.length === 0 )
      return ;
    this.rec['<%= $pn %>'] = parseInt(value);
%   } else {
    this.rec['<%= $pn %>'] = value;
%   }
  }

% }

% for (my $i = 0; $i < scalar(@properties); $i++) {
%   my $pn = $properties[$i];
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
%   next unless $readAllowed;
%   my $pt = $gt->getPropertyType($props->{ $pn });
%   my $class = $props->{ $pn }->{ class } // '';
%   my $units = $props->{ $pn }->{ units } // '';
%   my $format = $props->{ $pn }->{ format } // '';
  ['view_<%= $pn %>'](locale) {
    if (<%= $entry_id %>Base.prototype.hasOwnProperty('view_<%= $pn %>'))
      return super['view_<%= $pn %>'](locale);
% if ($pt eq 'boolean') {
    return SomiViewType.boolean(this.rec['<%= $pn %>'], locale);
% } elsif ($pt eq 'number') {
%  if ($units eq 'bytes') {
    return SomiViewUnit.datasize(this.rec['<%= $pn %>'], locale);
%  } elsif ($units eq 'seconds') {
%    if ($format eq 'time-stamp') {
    return SomiViewUnit.timestamp(this.rec['<%= $pn %>'], locale);
%    } else {
    return SomiViewUnit.period(this.rec['<%= $pn %>'], locale);
%    }
%  } else {
    return SomiViewType.number(this.rec['<%= $pn %>'], locale);
%  }
% } elsif ($pt eq 'integer') {
%  if ($units eq 'bytes') {
    return SomiViewUnit.datasize(this.rec['<%= $pn %>'], locale);
%  } elsif ($units eq 'seconds') {
%    if ($format eq 'time-stamp') {
    return SomiViewUnit.timestamp(this.rec['<%= $pn %>'], locale);
%    } else {
    return SomiViewUnit.period(this.rec['<%= $pn %>'], locale);
%    }
%  } else {
    return SomiViewType.integer(this.rec['<%= $pn %>'], locale);
%  }
% } elsif ($pt eq 'array') {
    return this.rec['<%= $pn %>'].join(' ');
% } elsif ($pt eq 'object') {
%   if ($class eq 'map-of-string-set') {
      let s = '';
      for (const tag of Object.keys(this.rec['<%= $pn %>']).toSorted()) {
        const tag_name = tag.includes(' ') ? ("\"" + tag + "\"") : tag;
        if (this.rec['<%= $pn %>'][tag].length === 0) {
          if (s.length)
            s += " ";
          s += tag_name;
          continue;
        }
        for (const value of this.rec['<%= $pn %>'][tag].toSorted()) {
          if (s.length)
            s += " ";
          let value_name = value.replace(/['"]/g, '\\$&');
          if (value_name.includes(" "))
            value_name = "\"" + value_name + "\"";
          s += tag_name + "=" + value_name;
        }
      }
      return s;
%   } else {
      return '{}';
%   }
% } elsif ($pt eq 'string') {
%    if ($units eq 'bytes') {
%      if ($format eq 'uint64') {
    return SomiViewUnit.datasize(BigInt(this.rec['<%= $pn %>']), locale);
%      } else {
    return SomiViewUnit.datasize(Number(this.rec['<%= $pn %>']), locale);
%      }
%    } elsif ($format eq 'date-time') {
    if (this.rec['<%= $pn %>'] === null) {
      return "---";
    } else {
      return SomiViewUnit.datetime(this.rec['<%= $pn %>'], locale);
    }
%    } else {
    if (!('<%= $pn %>' in this.rec) || this.rec['<%= $pn %>'] === null)
      return '';
    return this.rec['<%= $pn %>'];
%    }
% } else {
    if (!('<%= $pn %>' in this.rec) || this.rec['<%= $pn %>'] === null)
      return '';
    return this.rec['<%= $pn %>'];
% }
  }
% }

}

export { <%= $entry_id %> };
