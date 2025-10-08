const express = require('express');
const bodyParser = require('body-parser');
const mysql = require('mysql');
const cors = require('cors');

const app = express();
app.use(cors());
app.use(bodyParser.json());
app.use(bodyParser.urlencoded({ extended: true }));

// Cấu hình database
const db = mysql.createConnection({
  host: "localhost",
  user: "root",
  password: "", // XAMPP mặc định trống
  database: "esp_data"
});

db.connect(err => {
  if(err) {
    console.error('DB connection error:', err);
    return;
  }
  console.log("Connected to MySQL database");
});

// API nhận dữ liệu từ ESP32
app.post('/add', (req, res) => {
  const { temperature, humidity } = req.body;
  const sql = "INSERT INTO dht11_reading (temperature, humidity) VALUES (?, ?)";
  db.query(sql, [temperature, humidity], (err, result) => {
    if(err) {
      console.error(err);
      res.status(500).send("Database error");
      return;
    }
    res.send("Data inserted successfully");
  });
});

app.listen(3000, () => {
  console.log("Server running on port 3000");
});
