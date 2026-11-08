all:

CONFIG_TABLES = aeLocalTable.json aeRemoteTable.json aeACLTable.json storageTable.json routeTable.json \
    hl7ACLTable.json hl7ServiceTable.json hl7RemoteTable.json automationTable.json priorTable.json \
    proxyTable.json vnaStudyRetentionTable.json vnaStudyCompressionTable.json \
    statKeyTable.json \
    scalars.json \
    userAccountTable.json groupAccessTable.json oauthAccessTable.json clientAccountTable.json \
    workerTable.json certificateTable.json cryptoKeyTable.json incomingCallTable.json \
    metricCatalogTable.json metricValuesTable.json

test: $(CONFIG_TABLES)
	@$(foreach TBL,$(CONFIG_TABLES), \
	  ./check.pl $(TBL) ; \
	)
	@./check.pl scalars.json

# dev tool, show list of properties
show: $(CONFIG_TABLES)
	@./show.pl $(CONFIG_TABLES)

scopes: Scopes.pm ScopesList.pm

Scopes.pm: g/schema2tmpl.pl scopes.yaml g/Scopes.pm.mt
	g/schema2tmpl.pl scopes.yaml g/Scopes.pm.mt > $@

ScopesList.pm: g/schema2tmpl.pl scopes.yaml g/ScopesList.pm.mt
	g/schema2tmpl.pl scopes.yaml g/ScopesList.pm.mt > $@
