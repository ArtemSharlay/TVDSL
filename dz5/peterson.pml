/* HW5: Peterson mutual exclusion, two processes.
   Finite model: two processes, Boolean flags, turn in {0,1}.
   Each process repeatedly requests the critical section, enters it,
   performs one abstract step, and leaves it.
*/
bool flag0 = false;
bool flag1 = false;
byte turn = 0;

bool want0 = false;
bool want1 = false;
bool cs0 = false;
bool cs1 = false;

active proctype P0()
{
    do
    ::  want0 = true;
        flag0 = true;
        turn = 1;
        do
        :: (flag1 == false || turn == 0) -> break
        od;

        cs0 = true;
        skip;              /* abstract critical-section operation */
        cs0 = false;

        flag0 = false;
        want0 = false
    od
}

active proctype P1()
{
    do
    ::  want1 = true;
        flag1 = true;
        turn = 0;
        do
        :: (flag0 == false || turn == 1) -> break
        od;

        cs1 = true;
        skip;              /* abstract critical-section operation */
        cs1 = false;

        flag1 = false;
        want1 = false
    od
}

/* Safety: the critical sections are never occupied simultaneously. */
ltl p_mutex { [] (!(cs0 && cs1)) }

/* Safety: a process cannot be in its critical section without its flag. */
ltl p0_flag { [] (cs0 -> flag0) }
ltl p1_flag { [] (cs1 -> flag1) }

/* Liveness: every outstanding request is eventually admitted.
   Check these with Spin weak fairness enabled (-f). */
ltl p0_response { [] (want0 -> <> cs0) }
ltl p1_response { [] (want1 -> <> cs1) }

