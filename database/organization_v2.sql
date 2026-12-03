-- organization v2: object <-> row (Round 009)
-- Adds the three columns the current table lacks: class name (for reconstruction),
-- runtime action mask, and a JSON payload for non-relational state.
-- Apply on top of database/organization.sql (MySQL 5.7+ for JSON).

ALTER TABLE organization
  ADD COLUMN class_name varchar(64) DEFAULT NULL COMMENT 'C++ class name for reconstruction, e.g. Ccar' AFTER type,
  ADD COLUMN action bigint unsigned DEFAULT NULL COMMENT 'ACTION_T runtime action mask (64 bit)' AFTER class_name,
  ADD COLUMN payload json DEFAULT NULL COMMENT 'non-relational state (coord, Otime, lists) as JSON' AFTER value;

-- Relation rows reuse the same table: value_type='relation', relationship=<type>,
-- value_uuid=<target uuid>. No extra columns are required for relations.

-- Verification queries
-- SHOW COLUMNS FROM organization;
-- SELECT class_name, action, payload FROM organization WHERE value_type <> 'relation' LIMIT 1;
