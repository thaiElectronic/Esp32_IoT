from passlib.hash import sha256_crypt

users = {
    "BinhRuouMo": "03102004",
    "Test": "12345678"
}

with open("passwd.txt", "w") as f:
    for username, pw in users.items():
        # Dùng sha256_crypt thay vì bcrypt
        hashed = sha256_crypt.hash(pw)
        f.write(f"{username}:{hashed}\n")

print("created file passwd.txt success!")
