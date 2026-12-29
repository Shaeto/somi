% use SOMI::Utils::Units;
% my ($page, $widget) = @_;
<div>
  <table class="table">
    <thead>
      <tr>
        <th scope="col" class="col-1">{=!Storages!=}</th>
        <th scope="col" class="col-2"></th>
      </tr>
    </thead>
    <tbody>
      <tr>
       <td>{=!Number:!=}</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'storageNumber' ] ) %>}}</td>
      </tr>
      <tr>
       <td>{=!Studies:!=}</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'storagesStudies' ] ) %>}}</td>
      </tr>
      <tr>
       <td>{=!Size:!=}</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'storagesSize' ] ) %>}}</td>
      </tr>
    </tbody>
  </table>

  <table class="table">
    <thead>
      <tr>
        <th scope="col" class="col-1">{=!DICOM services!=}</th>
        <th scope="col" class="col-2"></th>
      </tr>
    </thead>
    <tbody>
      <tr>
       <td>{=!Number:!=}</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'aeLocalNumber' ] ) %>}}</td>
      </tr>
      <tr>
       <td>{=!Studies received:!=}</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'aeStudiesReceived' ] ) %>}}</td>
      </tr>
      <tr>
       <td>{=!Data received:!=}</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'aeBytesReceived' ] ) %>}}</td>
      </tr>
    </tbody>
  </table>

  <table class="table">
    <thead>
      <tr>
        <th scope="col" class="col-1">{=!DICOM routes!=}</th>
        <th scope="col" class="col-2"></th>
      </tr>
    </thead>
    <tbody>
      <tr>
       <td>{=!Number:!=}</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'routeNumber' ] ) %>}}</td>
      </tr>
      <tr>
       <td>{=!Studies routed!=}:</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'routeStudiesRouted' ] ) %>}}</td>
      </tr>
      <tr>
       <td>{=!Objects routed!=}:</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'routeObjectsRouted' ] ) %>}}</td>
      </tr>
      <tr>
       <td>{=!Data routed!=}:</td>
       <td>{{somi.widgets.control.scalar.output><%= $page->widgets->make_wparams( [ name => 'routeBytesRouted' ] ) %>}}</td>
      </tr>
    </tbody>
  </table>
</div>
