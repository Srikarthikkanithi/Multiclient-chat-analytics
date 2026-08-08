#!/bin/bash
# Usage: ./load_test.sh <select|fork|thread>
MODE=$1
NUM_CLIENTS=10

[ -z "$MODE" ] && echo "Usage: ./load_test.sh <mode>" && exit 1

echo "--- LOAD TEST: 20s MIXED (10s BCAST / 10s PVT) ---"

for i in $(seq 1 $NUM_CLIENTS); do
    TARGET_ID=$(( (i % NUM_CLIENTS) + 1 ))
    (
        # 1. Login Phase
        echo "user$i"; echo "password$i"
        sleep 2 

        # 2. Mixed Messaging Phase (20 seconds total)
        # We use a loop that runs for roughly 20 iterations with 1s sleeps
        for j in {1..20}; do
            if [ $j -le 10 ]; then
                # First 10s: Heavy on Broadcast
                echo "/b Load test broadcast $j from user$i"
            else
                # Second 10s: Heavy on Private
                echo "/p user$TARGET_ID Private message $j from user$i"
            fi
            
            # Small random jitter to prevent all clients hitting server at same microsecond
            sleep 0.$(( (RANDOM % 3) + 8 )) 
        done

        # 3. Explicit Logout
        echo "/exit"
        sleep 1 # Give the server time to process the exit packet
    ) | ./client $NUM_CLIENTS load $MODE > /dev/null &
done

wait
echo "Load test complete and all clients logged out."