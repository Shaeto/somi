\connect :DATABASE

START TRANSACTION;
INSERT INTO config (name, value) VALUES ('version', '0.01');

COMMIT;
