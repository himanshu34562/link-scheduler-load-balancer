#!/usr/bin/env python3
import time
import random
def create_demo_request_log(filename="lb_requests.log", num_requests=20):
    """Create demo request log to show throughput metrics"""
    base_time = int(time.time() * 1000)
    with open(filename, 'w') as f:
        for i in range(num_requests):
            conn_id = i + 1
            backend = random.randint(0, 3)
            start_ms = base_time + i * random.randint(100, 500)
            duration_ms = random.randint(50, 2000)
            f.write(f"START conn_id={conn_id} backend={backend} addr=127.0.0.1:900{backend+1} start_ms={start_ms}\n")
            if random.random() > 0.1:
                f.write(f"END conn_id={conn_id} backend={backend} duration_ms={duration_ms}\n")
    print(f"Created demo request log: {filename} with {num_requests} requests")
if __name__ == "__main__":
    create_demo_request_log()