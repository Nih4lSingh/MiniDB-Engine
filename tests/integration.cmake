cmake_minimum_required(VERSION 3.16)
string(RANDOM LENGTH 16 run_id)
set(TEST_DIR "${TEST_DIR}/${run_id}")
file(MAKE_DIRECTORY "${TEST_DIR}")
file(WRITE "${TEST_DIR}/setup.sql" "CREATE TABLE other (id INT);\nINSERT INTO other VALUES (123);\nCREATE TABLE users (id INT, score FLOAT, name TEXT);\nINSERT INTO users VALUES (1, 10, 'Asha');\nINSERT INTO users VALUES (2, 20, 'Ben');\nINSERT INTO users VALUES (3, NULL, 'Cara');\nCREATE INDEX score_idx ON users (score);\nINSERT INTO users VALUES (4, 20, 'Dina');\n")
execute_process(COMMAND "${MINIDB}" WORKING_DIRECTORY "${TEST_DIR}"
    INPUT_FILE "${TEST_DIR}/setup.sql" OUTPUT_VARIABLE setup ERROR_VARIABLE errors RESULT_VARIABLE status)
if(NOT status EQUAL 0 OR NOT errors STREQUAL "")
    message(FATAL_ERROR "Setup failed: ${status} ${errors} ${setup}")
endif()

function(check_query sql expected)
    file(WRITE "${TEST_DIR}/query.sql" "${sql}\n")
    execute_process(COMMAND "${MINIDB}" WORKING_DIRECTORY "${TEST_DIR}"
        INPUT_FILE "${TEST_DIR}/query.sql" OUTPUT_VARIABLE output ERROR_VARIABLE errors RESULT_VARIABLE status)
    if(NOT status EQUAL 0 OR NOT errors STREQUAL "")
        message(FATAL_ERROR "Query failed: ${sql}: ${status} ${errors}")
    endif()
    foreach(name IN ITEMS Asha Ben Cara Dina Eva cold cool zero warm missing extra)
        string(FIND "${output}" "'${name}'" position)
        if(name IN_LIST expected AND position EQUAL -1)
            message(FATAL_ERROR "Missing ${name} for ${sql}: ${output}")
        elseif(NOT name IN_LIST expected AND NOT position EQUAL -1)
            message(FATAL_ERROR "Unexpected ${name} for ${sql}: ${output}")
        endif()
    endforeach()
endfunction()

check_query("SELECT name FROM users WHERE score >= 20;" "Ben;Dina")
check_query("SELECT name FROM users WHERE 20 > score;" "Asha")
check_query("SELECT name FROM users WHERE score = 20;" "Ben;Dina")
check_query("SELECT name FROM users WHERE score != 20;" "Asha")
file(WRITE "${TEST_DIR}/duplicate.sql" "CREATE INDEX score_idx ON users (score);\n")
execute_process(COMMAND "${MINIDB}" WORKING_DIRECTORY "${TEST_DIR}"
    INPUT_FILE "${TEST_DIR}/duplicate.sql" OUTPUT_VARIABLE output ERROR_VARIABLE errors)
if(NOT errors MATCHES "already exists")
    message(FATAL_ERROR "Index definition was not restored: ${output} ${errors}")
endif()


set(users "${TEST_DIR}/memory/users.db")
set(other "${TEST_DIR}/memory/other.db")
file(READ "${users}" marker LIMIT 4)
if(NOT marker STREQUAL "MDB3" OR EXISTS "${TEST_DIR}/minidb.db")
    message(FATAL_ERROR "Expected per-table MDB3 storage")
endif()
file(SHA256 "${other}" untouched)
file(READ "${users}" before HEX)
check_query("INSERT INTO users VALUES (5, 30, 'Eva');" "")
file(READ "${users}" after HEX)
string(FIND "${after}" "${before}01" prefix)
file(SHA256 "${other}" current)
if(NOT prefix EQUAL 0 OR NOT current STREQUAL untouched)
    message(FATAL_ERROR "Row append changed existing data or another table")
endif()
check_query("SELECT name FROM users WHERE score = 30;" "Eva")
check_query("SELECT name FROM users;" "Asha;Ben;Cara;Dina;Eva")
check_query("CREATE INDEX id_idx ON users (id);" "")
file(READ "${users}" indexed HEX)
string(FIND "${indexed}" "${after}02" prefix)
if(NOT prefix EQUAL 0)
    message(FATAL_ERROR "Expected an appended index record")
endif()
check_query("SELECT name FROM users WHERE id = 3;" "Cara")

check_query("SELECT name FROM users WHERE score IS NULL;" "Cara")
check_query("SELECT name FROM users WHERE score IS NOT NULL;" "Asha;Ben;Dina;Eva")
check_query("CREATE TABLE checks (name TEXT, n INT, note TEXT);" "")
check_query("INSERT INTO checks (name) VALUES ('Ben');" "")
check_query("INSERT INTO checks VALUES ('Cara', 0, 'NULL');" "")
check_query("SELECT name FROM checks WHERE note IS NULL;" "Ben")
check_query("SELECT name FROM checks WHERE note IS NOT NULL;" "Cara")
check_query("SELECT name FROM checks WHERE n IS NULL;" "Ben")
check_query("SELECT name FROM checks WHERE n IS NOT NULL;" "Cara")

# Each check starts a new process. Exercise scans, live indexes and rebuilt indexes.
check_query("CREATE TABLE readings (n INT, temp FLOAT, label TEXT);
INSERT INTO readings VALUES (-10, -7, 'cold');
INSERT INTO readings VALUES (-2, -0.25, 'cool');
INSERT INTO readings VALUES (0, 0, 'zero');
INSERT INTO readings VALUES (3, 2.5, 'warm');
INSERT INTO readings VALUES (4, NULL, 'missing');
SELECT label FROM readings WHERE temp < 0;" "cold;cool")
check_query("SELECT label FROM readings WHERE n <= -2;" "cold;cool")
check_query("CREATE INDEX temp_idx ON readings (temp);
CREATE INDEX n_idx ON readings (n);
INSERT INTO readings VALUES (-1, -0.25, 'extra');
SELECT label FROM readings WHERE temp = -0.25;" "cool;extra")
check_query("SELECT label FROM readings WHERE temp = -0.25;" "cool;extra")
check_query("SELECT label FROM readings WHERE temp < -0.25;" "cold")
check_query("SELECT label FROM readings WHERE temp <= -0.25;" "cold;cool;extra")
check_query("SELECT label FROM readings WHERE -0.25 < temp;" "warm;zero")
check_query("SELECT label FROM readings WHERE temp >= -0.25;" "cool;extra;warm;zero")
check_query("SELECT label FROM readings WHERE temp != -0.25;" "cold;warm;zero")
check_query("SELECT label FROM readings WHERE n = -1;" "extra")
check_query("SELECT label FROM readings WHERE -2 > n;" "cold")
check_query("SELECT label FROM readings WHERE temp = -7.0;" "cold")

# Verify both scan and indexed predicates after rebuilding the indexes.
check_query("SELECT label FROM readings WHERE n < temp;" "cold;cool;extra")
check_query("SELECT label FROM readings WHERE -0.25 >= temp;" "cold;cool;extra")
check_query("SELECT label FROM readings WHERE -0.25 <= temp;" "cool;extra;zero;warm")
check_query("SELECT label FROM readings WHERE 'zero' = label;" "zero")
check_query("SELECT label FROM readings WHERE 2 < 1;" "")
check_query("SELECT label FROM readings WHERE 'a' < 'b';" "cold;cool;extra;zero;warm;missing")

# A row tag without any cells must fail during startup.
string(ASCII 1 row_tag)
file(APPEND "${users}" "${row_tag}")
file(WRITE "${TEST_DIR}/empty.sql" "")
execute_process(COMMAND "${MINIDB}" WORKING_DIRECTORY "${TEST_DIR}"
    INPUT_FILE "${TEST_DIR}/empty.sql" ERROR_VARIABLE errors RESULT_VARIABLE status)
if(NOT status STREQUAL "1" OR NOT errors MATCHES "Database file error")
    message(FATAL_ERROR "Incomplete row accepted or unexpected failure: ${status} ${errors}")
endif()
file(REMOVE_RECURSE "${TEST_DIR}")
