#!/bin/bash
# Usage: ./stress_test.sh <select|fork|thread>
MODE=$1
[ -z "$MODE" ] && echo "Usage: ./stress_test.sh <mode>" && exit 1

echo "--- STRESS TEST: RANDOMIZED INCREMENTAL WAVES ($MODE) ---"

CLIENT_PIDS=""

for wave in 5 10 15 20 25 30; do
    echo "Scaling to $wave active clients..."
    
    # Launch only the 5 NEW clients for this wave
    START=$(( wave - 4 ))
    for i in $(seq $START $wave); do
        TARGET_ID=$(( (i % wave) + 1 ))
        (
            echo "stress_u$i"
            echo "pass123"
            
            # Random initial startup delay (0-2s) so they don't all login at the exact same millisecond
            sleep 0.$(( RANDOM % 9 )) 

            while true; do
                # Randomly choose between Broadcast (0) or Private (1)
                CHOICE=$(( RANDOM % 2 ))
                
                if [ $CHOICE -eq 0 ]; then
                    echo "/b Random broadcast from u$i"
                else
                    echo "/p stress_u$TARGET_ID Random private from u$i"
                fi
                
                # Randomized sleep between 0.5s and 1.5s to stagger traffic
                # This ensures the server sees a steady stream of work, not bursts
                sleep 0.$(( (RANDOM % 10) + 5 ))
            done
        ) | ./client $wave stress $MODE > /dev/null &
        CLIENT_PIDS="$CLIENT_PIDS $!"
    done
    
    # Wait 20s for the Server Monitor to record the averaged metrics for this specific client count
    echo "Monitoring $wave clients for 20 seconds..."
    sleep 20
done

echo "Logging out all clients..."
kill $CLIENT_PIDS 2>/dev/null
wait
echo "Stress test complete."