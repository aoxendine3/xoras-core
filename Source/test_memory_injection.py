import asyncio
from xoras_sovereign_ai import SovereignBrain

async def run_test():
    print("==========================================")
    print("      XORAS MEMORY INJECTION TEST         ")
    print("==========================================\n")
    
    brain = SovereignBrain()
    await brain.check_health()
    
    print("\n[TEST] Injecting a raw memory via nomic-embed-text...")
    await brain.memory.memorize("BTCUSDT (Bitcoin) typically spikes at 04:00 UTC due to Asian market opens. High priority asset.")
    
    print("\n[TEST] Requesting Arbitrage Analysis for BTCUSDT...")
    # The brain should recall the memory regarding BTCUSDT before asking the LLM
    result = await brain.analyze_arbitrage_opportunity("BTCUSDT", "65000", "Binance", "Kraken")
    
    print(f"\n[RESULT] Decision: {result['decision']}")
    print(f"[RESULT] Confidence: {result['confidence']}")
    print(f"[RESULT] Reasoning: {result['reasoning']}")
    print("\n==========================================")

if __name__ == "__main__":
    asyncio.run(run_test())
