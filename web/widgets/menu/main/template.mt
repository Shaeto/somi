<% my ($page, $widget, $menu) = @_;
  my @locales = (ru_RU => 'Русский', en_EN => 'English');
  my $locale = $page->locale;
%><!-- load menu icons -->
<svg xmlns="http://www.w3.org/2000/svg" class="d-none">
  <symbol id="user-properties" viewBox="0 0 448 512">
    <path d="M304 128a80 80 0 1 0 -160 0 80 80 0 1 0 160 0zM96 128a128 128 0 1 1 256 0A128 128 0 1 1 96 128zM49.3 464H398.7c-8.9-63.3-63.3-112-129-112H178.3c-65.7 0-120.1 48.7-129 112zM0 482.3C0 383.8 79.8 304 178.3 304h91.4C368.2 304 448 383.8 448 482.3c0 16.4-13.3 29.7-29.7 29.7H29.7C13.3 512 0 498.7 0 482.3z"/>
  </symbol>
</svg>
<nav class="navbar navbar-expand-lg navbar-dark fixed-top bg-dark">
  <div class="container-fluid">
    <a class="navbar-brand" href="#">{=!SOMI!=}</a>
    <button class="navbar-toggler collapsed" type="button" data-bs-toggle="collapse" data-bs-target="#navbarNavDarkDropdown" aria-controls="navbarNavDarkDropdown" aria-expanded="false" aria-label="Toggle navigation">
      <span class="navbar-toggler-icon"></span>
    </button>
    <div class="collapse navbar-collapse" id="navbarNavDarkDropdown">
      <ul class="navbar-nav">
% for my $i (@{$menu}) {
        <li class="nav-item dropdown">
          <button
            class="btn btn-dark dropdown-toggle"
            data-bs-toggle="dropdown"
            aria-expanded="false">
            <%= $i->{ name } %>
          </button>
  % if (exists($i->{ menu })) {
          <ul class="dropdown-menu dropdown-menu-dark">
    % for my $j (@{$i->{ menu }}) {
%       if ($j->{ divider }) {
            <li><hr class="dropdown-divider" /></li>
%         next;
%       }

            <li>
              <a class="dropdown-item" href="<%= $j->{ href } %>"><%= $j->{ name } %></a>
            </li>
    % }
          </ul>
  % }
        </li>
% }
      </ul>
      <ul class="navbar-nav flex-row flex-wrap ms-md-auto">
        <li class="nav-item dropdown">
          <button
            type="button"
            class="btn btn-link nav-link py-2 px-0 px-lg-2 dropdown-toggle"
            data-bs-toggle="dropdown"
            aria-expanded="false"
            data-bs-display="static">
            <svg class="bi"><use href="#user-properties"></use></svg>
          </button>
          <ul class="dropdown-menu dropdown-menu-end">
            <li><h6 class="dropdown-header text-center"><%= $page->user->name %></h6></li>
            <li><hr class="dropdown-divider" /></li>
            <li>
%  my $user_id = $page->user->id;
%  if (length($user_id) && $page->user->roles->canWrite(SOMI::Scopes::USERS . ":$user_id")) {
              <a class="dropdown-item" onclick="somi.home.goto('somi.widgets.config.userAccountTable.modify', { recid: '<%== $user_id %>' })">{=!Account!=}</a>
%  } elsif (length($user_id) && $page->user->roles->canRead(SOMI::Scopes::USERS . ":$user_id")) {
              <a class="dropdown-item" onclick="somi.home.goto('somi.widgets.config.userAccountTable.view', { recid: '<%== $user_id %>' })">{=!Account!=}</a>
%  }
            </li>
% if (scalar(@locales)) {
            <li><hr class="dropdown-divider" /></li>
            <li><h6 class="dropdown-header">{=!Language!=}</h6></li>
%   for (my $l = 0; $l < scalar(@locales); $l += 2) {
            <li><a class="dropdown-item<%= ($locales[$l] eq $locale) ? ' active' : '' %>" onclick="somi.session_locale('<%= $locales[$l] %>')"><%== $locales[$l+1] %></a>
%   }
% }
            <li><hr class="dropdown-divider" /></li>
            <li>
              <a class="dropdown-item" onclick="somi.logout()">{=!Sign Out!=}</a>
            </li>
          </ul>
        </li>
        <li class="nav-item py-2 py-lg-1 col-12 col-lg-auto">
          <div class="vr d-none d-lg-flex h-100 mx-lg-2 text-white"></div>
          <hr class="d-lg-none my-2 text-white-50">
        </li>
        <li class="nav-item dropdown">
          <button class="btn btn-link nav-link py-2 px-0 px-lg-2 dropdown-toggle d-flex align-items-center" id="bd-theme" type="button" aria-expanded="false" data-bs-toggle="dropdown" data-bs-display="static" aria-label="Toggle theme (light)">
            <svg class="bi my-1 theme-icon-active"><use href="#sun-fill"></use></svg>
            <span class="d-lg-none ms-2" id="bd-theme-text">Toggle theme</span>
          </button>
          <ul class="dropdown-menu dropdown-menu-end" aria-labelledby="bd-theme-text">
            <li>
              <button type="button" class="dropdown-item d-flex align-items-center active" data-bs-theme-value="light" aria-pressed="true">
                <svg class="bi me-2 opacity-50"><use href="#sun-fill"></use></svg>
                  Light
                  <svg class="bi ms-auto d-none"><use href="#check2"></use></svg>
              </button>
            </li>
            <li>
              <button type="button" class="dropdown-item d-flex align-items-center" data-bs-theme-value="dark" aria-pressed="false">
                <svg class="bi me-2 opacity-50"><use href="#moon-stars-fill"></use></svg>
                  Dark
                <svg class="bi ms-auto d-none"><use href="#check2"></use></svg>
              </button>
            </li>
            <li>
              <button type="button" class="dropdown-item d-flex align-items-center" data-bs-theme-value="auto" aria-pressed="false">
                <svg class="bi me-2 opacity-50"><use href="#circle-half"></use></svg>
                  Auto
                <svg class="bi ms-auto d-none"><use href="#check2"></use></svg>
              </button>
            </li>
          </ul>
        </li>
      </ul>
    </div>
  </div>
</nav>
