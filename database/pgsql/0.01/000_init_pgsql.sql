-- add somi database user

-- create role
CREATE USER somi;

-- create database
CREATE DATABASE :DATABASE OWNER somi ENCODING 'UTF8';

\connect :DATABASE

-- create user dedicated schema
CREATE SCHEMA IF NOT EXISTS somi AUTHORIZATION somi;

GRANT ALL ON SCHEMA somi TO somi;
GRANT ALL PRIVILEGES ON SCHEMA somi TO somi;
ALTER DEFAULT PRIVILEGES IN SCHEMA somi GRANT ALL ON TABLES TO somi;
