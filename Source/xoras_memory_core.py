import json
import os
import aiohttp
import numpy as np
import time

class MemoryCore:
    def __init__(self, db_path="xoras_memory.json", embed_model="nomic-embed-text:latest"):
        self.db_path = db_path
        self.embed_model = embed_model
        self.endpoint = "http://localhost:11434/api/embeddings"
        self.memory_bank = [] # List of dicts: {"text": str, "vector": list, "timestamp": float, "domain": str, "metadata": dict}
        self.matrix = None
        self.matrix_norms = None
        self._load_memory()

    def _classify_domain(self, text):
        """Auto-classifies memory domain based on lexical patterns."""
        text_lower = text.lower()
        if any(indicator in text_lower for indicator in ["class ", "import ", "def ", "include ", "void ", "pragma ", "file:"]):
            return "codebase"
        elif any(indicator in text_lower for indicator in ["btcusdt", "ethusdt", "ticker", "arbitrage", "trade", "exchange", "spread"]):
            return "market_telemetry"
        else:
            return "general"

    def _build_matrix_cache(self):
        """Builds a cached numpy matrix and norm array for hyper-fast vectorized calculations."""
        if self.memory_bank:
            self.matrix = np.array([m["vector"] for m in self.memory_bank])
            self.matrix_norms = np.linalg.norm(self.matrix, axis=1)
            # Prevent division by zero
            self.matrix_norms[self.matrix_norms == 0] = 1e-9
            print(f"[MEMORY-CORE] Pre-computed cache matrices. Shape: {self.matrix.shape}")
        else:
            self.matrix = None
            self.matrix_norms = None

    def _load_memory(self):
        if os.path.exists(self.db_path):
            try:
                with open(self.db_path, "r") as f:
                    self.memory_bank = json.load(f)
                print(f"[MEMORY-CORE] Loaded {len(self.memory_bank)} memories.")
                
                # Perform database schema migration for horizontal attributes (Backward Compatibility)
                migrated = False
                current_time = time.time()
                for idx, memory in enumerate(self.memory_bank):
                    # Check timestamp
                    if "timestamp" not in memory:
                        # Stagger timestamps backward to preserve chronological order for historical data
                        memory["timestamp"] = current_time - (len(self.memory_bank) - idx) * 3600
                        migrated = True
                    # Check domain
                    if "domain" not in memory:
                        memory["domain"] = self._classify_domain(memory["text"])
                        migrated = True
                    # Check metadata
                    if "metadata" not in memory:
                        memory["metadata"] = {}
                        migrated = True
                
                if migrated:
                    print(f"[MEMORY-CORE] Schema migration complete. Saving updated history...")
                    self._save_memory()
                    
                self._build_matrix_cache()
            except Exception as e:
                print(f"[MEMORY-CORE] Error loading memory: {e}")

    def _save_memory(self):
        try:
            with open(self.db_path, "w") as f:
                json.dump(self.memory_bank, f)
        except Exception as e:
            print(f"[MEMORY-CORE] Error saving memory: {e}")

    async def _get_embedding(self, text):
        """Fetches the mathematical vector for a piece of text using the small model."""
        try:
            async with aiohttp.ClientSession() as session:
                payload = {"model": self.embed_model, "prompt": text}
                async with session.post(self.endpoint, json=payload) as response:
                    if response.status == 200:
                        data = await response.json()
                        return data.get("embedding", [])
        except Exception as e:
            print(f"[MEMORY-CORE] Exception: {e}")
        
        # Fallback to deterministic algorithmic embedding for maximum OPSEC offline mode
        import hashlib
        h = hashlib.sha256(text.encode()).digest()
        fallback_vector = [(b / 255.0) - 0.5 for b in h] * 24 # 768-dimensional vector
        return fallback_vector

    async def memorize(self, text, domain=None, metadata=None):
        """Encodes text into a vector and saves it horizontally."""
        vector = await self._get_embedding(text)
        if vector:
            chosen_domain = domain if domain else self._classify_domain(text)
            self.memory_bank.append({
                "text": text,
                "vector": vector,
                "timestamp": time.time(),
                "domain": chosen_domain,
                "metadata": metadata or {}
            })
            self._save_memory()
            self._build_matrix_cache()
            print(f"[MEMORY-CORE] Memorized (Domain: {chosen_domain}): '{text[:30]}...'")

    async def recall(self, query, domain=None, time_decay_lambda=None):
        """Searches memory horizontally within a specific domain partition, applying time decay if set."""
        if not self.memory_bank or self.matrix is None:
            return None

        # Step 1: Perform horizontal slicing (domain partition filtering)
        if domain:
            matching_indices = [i for i, m in enumerate(self.memory_bank) if m.get("domain") == domain]
        else:
            matching_indices = list(range(len(self.memory_bank)))

        if not matching_indices:
            print(f"[MEMORY-CORE] No memories found in domain partition: '{domain}'")
            return None

        query_vector = await self._get_embedding(query)
        if not query_vector:
            return None

        # Convert to numpy array
        q_vec = np.array(query_vector)
        q_norm = np.linalg.norm(q_vec)
        if q_norm == 0:
            q_norm = 1e-9

        # Slice sub-matrix and sub-norms horizontally for the domain partition
        sub_matrix = self.matrix[matching_indices]
        sub_norms = self.matrix_norms[matching_indices]

        # Calculate cosine similarities for the subset
        dots = np.dot(sub_matrix, q_vec)
        similarities = dots / (sub_norms * q_norm)

        # Step 2: Apply temporal decay (horizontal time weighting)
        if time_decay_lambda is not None:
            current_time = time.time()
            time_diffs = np.array([current_time - self.memory_bank[idx]["timestamp"] for idx in matching_indices])
            decay_weights = np.exp(-time_decay_lambda * time_diffs)
            similarities = similarities * decay_weights

        best_idx_in_subset = np.argmax(similarities)
        best_score = similarities[best_idx_in_subset]

        # Return if confidence is reasonable
        if best_score > -1.0:
            real_db_index = matching_indices[best_idx_in_subset]
            return self.memory_bank[real_db_index]["text"]
        return None

