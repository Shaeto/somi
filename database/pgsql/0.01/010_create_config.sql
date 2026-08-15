\connect :DATABASE

CREATE SEQUENCE somi.config_recid_seq START 1;

CREATE TABLE somi.config (
    recid integer DEFAULT nextval('config_recid_seq') PRIMARY KEY,
    created timestamp with time zone DEFAULT now(),
    updated timestamp with time zone,
    name text NOT NULL,
    value text
);

CREATE UNIQUE INDEX idx_config_name ON somi.config (name);
