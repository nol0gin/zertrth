-- ztrth probe: PostgreSQL 18 float8 / json / jsonb specials boundary
-- Runs on an isolated instance, e.g.:
--   initdb -D /tmp/zt_pg -U ztprobe --auth=trust
--   pg_ctl -D /tmp/zt_pg -o '-p 5433' start
--   psql -h 127.0.0.1 -p 5433 -U ztprobe -d postgres -f probes/postgres_specials.sql
-- No drivers, no pip: bits are read via encode(float8send(v),'hex') in pure SQL.
-- The probe is a witness (probes/ПРОТОКОЛ.md); the judge is zt_judge.

\set ON_ERROR_STOP off

-- S1. float8 column: internal storage, bit-for-bit
SELECT 'f8_nan    ' || encode(float8send('NaN'::float8),'hex');
SELECT 'f8_inf    ' || encode(float8send('Infinity'::float8),'hex');
SELECT 'f8_-inf   ' || encode(float8send('-Infinity'::float8),'hex');
SELECT 'f8_-0     ' || encode(float8send(-0.0::float8),'hex');
SELECT 'f8_sub    ' || encode(float8send(4.9406564584124654e-324::float8),'hex');
SELECT 'f8_nan_eq ' || ('NaN'::float8 = 'NaN'::float8)::text;  -- true (PG policy, not IEEE)

-- S2. float8 -> jsonb (to_jsonb): class substitution zone
SELECT 'jb_nan    ' || to_jsonb('NaN'::float8)::text;            -- "NaN" (string!)
SELECT 'jb_inf    ' || to_jsonb('Infinity'::float8)::text;       -- "Infinity" (string!)
SELECT 'jb_-0     ' || to_jsonb(-0.0::float8)::text;             -- 0 (sign gone)
SELECT 'jb_sub    ' || to_jsonb(4.9406564584124654e-324::float8)::text;  -- exact decimal

-- S2b. float8 -> json (row_to_json): text lane keeps the sign
SELECT 'j_-0      ' || (SELECT row_to_json(t) FROM (SELECT -0.0::float8 AS v) t)::text;   -- {"v":-0}
SELECT 'j_inf     ' || (SELECT row_to_json(t) FROM (SELECT 'Infinity'::float8 AS v) t)::text; -- {"v":"Infinity"}

-- S3. text -> jsonb -> float8 roundtrips
SELECT 'in_nan    ' || ('{"v": NaN}'::jsonb ->> 'v');            -- ERROR: Token "NaN" is invalid
SELECT 'in_-0     ' || encode(float8send((('{"v": -0.0}'::jsonb ->> 'v')::float8)),'hex');     -- 000...0 sign lost
SELECT 'in_-0j    ' || encode(float8send((('{"v": -0.0}'::json  ->> 'v')::float8)),'hex');     -- 800...0 kept (text lane)
SELECT 'in_sub    ' || encode(float8send((('{"v": 4.9406564584124654e-324}'::jsonb ->> 'v')::float8)),'hex');  -- bits kept
SELECT 'in_-sub   ' || encode(float8send((('{"v": -4.9406564584124654e-324}'::jsonb ->> 'v')::float8)),'hex'); -- bits kept
SELECT 'in_1e400  ' || jsonb_typeof('{"v": 1e400}'::jsonb -> 'v');  -- number: exact decimal, no overflow

-- S4. string-substitution lane: is the value recoverable by a symmetric cast?
SELECT 'rt_inf    ' || encode(float8send((to_jsonb('Infinity'::float8) #>> '{}')::float8),'hex');   -- bits back
SELECT 'rt_-inf   ' || encode(float8send((to_jsonb('-Infinity'::float8) #>> '{}')::float8),'hex');  -- bits back
SELECT 'rt_nan    ' || encode(float8send((to_jsonb('NaN'::float8) #>> '{}')::float8),'hex');        -- bits back
