#!/usr/bin/env python3

import os

print("Content-Type: text/html")
print("")
print("<!DOCTYPE html>")
print("<html>")
print("<head><title>CGI Test</title></head>")
print("<body>")
print("<h1>Python CGI Works!</h1>")
print("<h2>Environment:</h2>")
print("<ul>")
for key, value in sorted(os.environ.items()):
    print("<li><b>{}</b>: {}</li>".format(key, value))
print("</ul>")
print("<p><a href='/'>Back to Home</a></p>")
print("</body>")
print("</html>")