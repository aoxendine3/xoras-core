import asyncio
import uuid
import random
import time

class XorasParticle:
    """
    A lightweight, highly concurrent subagent (particle) in the Xoras System.
    """
    def __init__(self, rank="Scout"):
        self.id = str(uuid.uuid4())[:8]
        self.rank = rank
        self.status = "INITIALIZING"
        self.work_completed = 0
        self.birth_time = time.time()

    async def execute_task(self, task_payload):
        """
        Asynchronously executes a task payload.
        """
        self.status = "EXECUTING"
        # Simulate processing time based on task complexity
        processing_time = random.uniform(0.01, 0.1)
        await asyncio.sleep(processing_time)
        
        self.work_completed += 1
        self.status = "IDLE"
        
        return {
            "particle_id": self.id,
            "rank": self.rank,
            "result": f"Processed {task_payload}",
            "time_taken": processing_time
        }

    def get_metrics(self):
        return {
            "id": self.id,
            "rank": self.rank,
            "tasks_done": self.work_completed,
            "uptime": time.time() - self.birth_time
        }
