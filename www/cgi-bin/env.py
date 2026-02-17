#!/usr/bin/env python3

import os

print("Content-Type: text/html\r")
print("\r")
print("""<!DOCTYPE html>
<html>
<head>
	<title>CGI Environment Variables</title>
	<style>
		table { border-collapse: collapse; margin: 20px 0; }
		th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }
		th { background-color: #4CAF50; color: white; }
		tr:nth-child(even) { background-color: #f2f2f2; }
	</style>
</head>
<body>
	<h1>CGI Environment Variables</h1>
	<table>
		<tr><th>Variable</th><th>Value</th></tr>""")

for key, value in os.environ.items():
	print(f"		<tr><td>{key}</td><td>{value}</td></tr>")

print("""	</table>
	<a href="/">Back to Home</a>
</body>
</html>""")