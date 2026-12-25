CREATE SCHEMA IF NOT EXISTS statistics AUTHORIZATION somi;

CREATE TABLE somi.document (
    created timestamp with time zone NOT NULL,
    updated timestamp with time zone,
    urn text NOT NULL,
    meta jsonb,
    content_type text NOT NULL,
    url text NOT NULL
);


CREATE SEQUENCE somi.document_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE SEQUENCE somi.hl7_messages_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.hl7_messages (
    recid integer DEFAULT nextval('somi.hl7_messages_recid_seq'::regclass) NOT NULL,
    created timestamp with time zone DEFAULT now(),
    updated timestamp with time zone,
    fk_storage integer NOT NULL,
    uid text NOT NULL,
    msg_id text NOT NULL,
    msg_type text,
    msg_size integer DEFAULT 0,
    message jsonb NOT NULL,
    meta jsonb
);

CREATE SEQUENCE somi.keyvalues_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.keyvalues (
    recid integer DEFAULT nextval('somi.keyvalues_recid_seq'::regclass) NOT NULL,
    created timestamp without time zone DEFAULT now(),
    expire timestamp without time zone,
    lifetime integer DEFAULT 0,
    key text NOT NULL,
    data jsonb
);

CREATE SEQUENCE somi.object_pk_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.object (
    recid bigint DEFAULT nextval('somi.object_pk_recid_seq'::regclass) NOT NULL,
    fk_series bigint NOT NULL,
    uid text NOT NULL,
    dicom_size bigint DEFAULT 0,
    other_size bigint DEFAULT 0
);

CREATE SEQUENCE somi.patient_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.patient (
    recid bigint DEFAULT nextval('somi.patient_recid_seq'::regclass) NOT NULL,
    created timestamp with time zone DEFAULT now(),
    updated timestamp with time zone,
    fk_storage bigint NOT NULL,
    name text NOT NULL,
    id text NOT NULL,
    id_issuer text,
    birth_date date,
    birth_time time without time zone,
    death_date date,
    death_time time without time zone,
    sex text,
    medical_alerts text,
    ethnic_group text,
    military_rank text,
    religion text,
    other_names text,
    other_ids text,
    phone_numbers text,
    address text,
    ssn text,
    driver_license text,
    marital_status text,
    comments text,
    is_onhold boolean DEFAULT false,
    uid text NOT NULL
);

CREATE SEQUENCE somi.route_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.route (
    recid bigint DEFAULT nextval('somi.route_recid_seq'::regclass) NOT NULL,
    created timestamp with time zone DEFAULT now(),
    updated timestamp with time zone,
    fk_study bigint NOT NULL,
    pref_uid text,
    path_uid text NOT NULL,
    caller text NOT NULL,
    callee text NOT NULL,
    type text DEFAULT 'route'::text,
    priority integer DEFAULT 1,
    finished timestamp with time zone,
    status text,
    bytes_sent bigint DEFAULT 0,
    time_sent integer DEFAULT 0,
    objects_sent integer DEFAULT 0,
    CONSTRAINT route_type_check CHECK ((type = ANY (ARRAY['route'::text, 'manual'::text])))
);

CREATE SEQUENCE somi.series_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.series (
    recid bigint DEFAULT nextval('somi.series_recid_seq'::regclass) NOT NULL,
    fk_study bigint NOT NULL,
    uid text NOT NULL,
    modality text,
    number integer,
    institution text,
    station text,
    num_images integer DEFAULT 0,
    dicom_size bigint DEFAULT 0,
    other_size bigint DEFAULT 0
);

CREATE SEQUENCE somi.storage_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.storage (
    recid integer DEFAULT nextval('somi.storage_recid_seq'::regclass) NOT NULL,
    created timestamp with time zone DEFAULT now(),
    updated timestamp with time zone,
    name text NOT NULL,
    type text,
    description text
);

CREATE SEQUENCE somi.study_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.study (
    recid bigint DEFAULT nextval('somi.study_recid_seq'::regclass) NOT NULL,
    created timestamp with time zone DEFAULT now(),
    updated timestamp with time zone,
    fk_patient bigint NOT NULL,
    fk_visit integer,
    uid text NOT NULL,
    study_date date,
    study_time time without time zone,
    accession_number text,
    study_id text,
    refphysname text,
    description text,
    patient_age text,
    patient_size text,
    patient_weight text,
    occupation text,
    patient_state text,
    pregnancy_status integer,
    verified text DEFAULT 'no'::text,
    priority text DEFAULT 'normal'::text,
    urgency timestamp with time zone,
    completed timestamp with time zone,
    is_onhold boolean DEFAULT false,
    source_ae text,
    source_host text,
    local_ae text,
    local_host text,
    local_port integer,
    compressed timestamp with time zone,
    routed smallint DEFAULT 0 NOT NULL,
    commited smallint DEFAULT 0 NOT NULL
);

CREATE SEQUENCE somi.worklist_recid_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;

CREATE TABLE somi.worklist (
    recid bigint DEFAULT nextval('somi.worklist_recid_seq'::regclass) NOT NULL,
    created timestamp with time zone DEFAULT now(),
    updated timestamp with time zone,
    fk_storage bigint NOT NULL,
    uid text NOT NULL,
    study_uid text,
    accession_number text,
    modality text,
    pat_id text,
    pat_name text,
    pat_birth_date date,
    pat_birth_time time without time zone,
    ref_phys text,
    req_phys text,
    req_proc_descr text,
    sps_station_ae text,
    sps_station_name text,
    sps_perf_phys text,
    sps_id text,
    sps_descr text,
    sps_start_date date,
    sps_start_time time without time zone,
    sps_start timestamp without time zone,
    sps_status text
);

CREATE TABLE statistics.logs (
    "time" timestamp with time zone NOT NULL,
    len integer NOT NULL,
    num_unknown integer,
    num_error integer,
    num_warn integer,
    num_info integer,
    num_notice integer,
    num_debug integer
);

CREATE TABLE statistics.metric_values (
    metric_time timestamp with time zone NOT NULL,
    metric_id integer NOT NULL,
    metric_value double precision NOT NULL
);

ALTER TABLE ONLY somi.document
    ADD CONSTRAINT document_urn_key UNIQUE (urn);

ALTER TABLE ONLY somi.hl7_messages
    ADD CONSTRAINT hl7_messages_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.keyvalues
    ADD CONSTRAINT keyvalues_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.object
    ADD CONSTRAINT object_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.patient
    ADD CONSTRAINT patient_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.object
    ADD CONSTRAINT pkx_object UNIQUE (fk_series, uid);

ALTER TABLE ONLY somi.patient
    ADD CONSTRAINT pkx_patient UNIQUE (fk_storage, uid);

ALTER TABLE ONLY somi.route
    ADD CONSTRAINT pkx_route UNIQUE (fk_study, path_uid);

ALTER TABLE ONLY somi.series
    ADD CONSTRAINT pkx_series UNIQUE (fk_study, uid);

ALTER TABLE ONLY somi.storage
    ADD CONSTRAINT pkx_storage UNIQUE (name);

ALTER TABLE ONLY somi.study
    ADD CONSTRAINT pkx_study UNIQUE (fk_patient, uid);

ALTER TABLE ONLY somi.worklist
    ADD CONSTRAINT pkx_workitem UNIQUE (fk_storage, uid);

ALTER TABLE ONLY somi.route
    ADD CONSTRAINT route_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.series
    ADD CONSTRAINT series_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.storage
    ADD CONSTRAINT storage_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.study
    ADD CONSTRAINT study_pkey PRIMARY KEY (recid);

ALTER TABLE ONLY somi.worklist
    ADD CONSTRAINT worklist_pkey PRIMARY KEY (recid);

CREATE INDEX fkx_patient_study ON somi.study USING btree (fk_patient);

CREATE INDEX fkx_series_object ON somi.object USING btree (fk_series);

CREATE INDEX fkx_storage_patient ON somi.patient USING btree (fk_storage);

CREATE INDEX fkx_study_route ON somi.route USING btree (fk_study);

CREATE INDEX fkx_study_series ON somi.series USING btree (fk_study);

CREATE INDEX fkx_visit_study ON somi.study USING btree (fk_visit);

CREATE INDEX idx_callee_route ON somi.route USING btree (callee);

CREATE INDEX idx_caller_route ON somi.route USING btree (caller);

CREATE INDEX idx_hl7_messages_created ON somi.hl7_messages USING btree (created);

CREATE INDEX idx_hl7_messages_msg_id ON somi.hl7_messages USING btree (msg_id);

CREATE INDEX idx_hl7_messages_msg_type ON somi.hl7_messages USING btree (msg_type);

CREATE UNIQUE INDEX idx_keyvalues_key ON somi.keyvalues USING btree (key);

CREATE INDEX idx_modality ON somi.series USING btree (modality);

CREATE INDEX idx_object_uid ON somi.object USING btree (uid);

CREATE INDEX idx_path_uid_route ON somi.route USING btree (path_uid);

CREATE INDEX idx_patient_id ON somi.patient USING btree (id);

CREATE INDEX idx_patient_id_u ON somi.patient USING btree (upper(id));

CREATE INDEX idx_patient_name ON somi.patient USING btree (name);

CREATE INDEX idx_patient_name_u ON somi.patient USING btree (upper(name));

CREATE INDEX idx_patient_ssn ON somi.patient USING btree (ssn);

CREATE INDEX idx_pref_uid_route ON somi.route USING btree (pref_uid);

CREATE INDEX idx_series_instname ON somi.series USING btree (institution);

CREATE INDEX idx_series_instname_u ON somi.series USING btree (upper(institution));

CREATE INDEX idx_series_station ON somi.series USING btree (station);

CREATE INDEX idx_series_station_u ON somi.series USING btree (upper(station));

CREATE INDEX idx_series_uid ON somi.series USING btree (uid);

CREATE UNIQUE INDEX idx_storage_name ON somi.storage USING btree (name);

CREATE INDEX idx_study_accnum ON somi.study USING btree (accession_number);

CREATE INDEX idx_study_accnum_u ON somi.study USING btree (upper(accession_number));

CREATE INDEX idx_study_date ON somi.study USING btree (study_date);

CREATE INDEX idx_study_priority ON somi.study USING btree (priority);

CREATE INDEX idx_study_refphys ON somi.study USING btree (refphysname);

CREATE INDEX idx_study_refphys_u ON somi.study USING btree (upper(refphysname));

CREATE INDEX idx_study_routed ON somi.study USING btree (routed);

CREATE INDEX idx_study_studyid ON somi.study USING btree (study_id);

CREATE INDEX idx_study_studyid_u ON somi.study USING btree (upper(study_id));

CREATE INDEX idx_study_time ON somi.study USING btree (study_time);

CREATE INDEX idx_study_uid ON somi.study USING btree (uid);

CREATE INDEX idx_study_verified ON somi.study USING btree (verified);

CREATE INDEX idx_workitem_accnum_u ON somi.worklist USING btree (upper(accession_number));

CREATE INDEX idx_workitem_mod_u ON somi.worklist USING btree (upper(modality));

CREATE INDEX idx_workitem_patid_u ON somi.worklist USING btree (upper(pat_id));

CREATE INDEX idx_workitem_start ON somi.worklist USING btree (sps_start);

CREATE INDEX idx_workitem_start_date ON somi.worklist USING btree (sps_start_date);

CREATE INDEX idx_workitem_start_time ON somi.worklist USING btree (sps_start_time);

CREATE INDEX idx_workitem_stat_ae_u ON somi.worklist USING btree (upper(sps_station_ae));

CREATE INDEX idx_workitem_status_u ON somi.worklist USING btree (upper(sps_status));

CREATE INDEX idx_workitem_uid ON somi.worklist USING btree (uid);

-- BRIN-индекс для последовательных временных данных метрик
CREATE INDEX idx_metric_values_time_brin ON statistics.metric_values USING brin (metric_time);

-- составной B-Tree индекс для мгновенной фильтрации конкретных метрик внутри временного окна
CREATE INDEX idx_metric_values_id_time ON statistics.metric_values (metric_id, metric_time DESC);

ALTER TABLE ONLY somi.hl7_messages
    ADD CONSTRAINT hl7_messages_fk_storage_fkey FOREIGN KEY (fk_storage) REFERENCES somi.storage(recid) ON UPDATE CASCADE ON DELETE CASCADE;

ALTER TABLE ONLY somi.object
    ADD CONSTRAINT object_fk_series_fkey FOREIGN KEY (fk_series) REFERENCES somi.series(recid) ON UPDATE CASCADE ON DELETE CASCADE;

ALTER TABLE ONLY somi.patient
    ADD CONSTRAINT patient_fk_storage_fkey FOREIGN KEY (fk_storage) REFERENCES somi.storage(recid) ON UPDATE CASCADE ON DELETE CASCADE;

ALTER TABLE ONLY somi.route
    ADD CONSTRAINT route_fk_study_fkey FOREIGN KEY (fk_study) REFERENCES somi.study(recid) ON UPDATE CASCADE ON DELETE CASCADE;

ALTER TABLE ONLY somi.series
    ADD CONSTRAINT series_fk_study_fkey FOREIGN KEY (fk_study) REFERENCES somi.study(recid) ON UPDATE CASCADE ON DELETE CASCADE;

ALTER TABLE ONLY somi.study
    ADD CONSTRAINT study_fk_patient_fkey FOREIGN KEY (fk_patient) REFERENCES somi.patient(recid) ON UPDATE CASCADE ON DELETE CASCADE;

ALTER TABLE ONLY somi.worklist
    ADD CONSTRAINT worklist_fk_storage_fkey FOREIGN KEY (fk_storage) REFERENCES somi.storage(recid) ON UPDATE CASCADE ON DELETE CASCADE;

