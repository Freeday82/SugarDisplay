import urllib.request
import json
req = urllib.request.Request("https://www.srf.ch/meteoapi/forecastpoint/47.0360,8.1448", headers={"User-Agent": "Mozilla/5.0"})
with urllib.request.urlopen(req) as response:
    data = json.loads(response.read().decode())
    forecast = data.get("forecast", {})
    keys = list(forecast.keys())
    if keys:
        days = forecast[keys[0]].get("days", [])
        for i, d in enumerate(days[:3]):
            print(f"Day {i}: max {d.get('TX_C')}, min {d.get('TN_C')}, code {d.get('symbol_code')}")
