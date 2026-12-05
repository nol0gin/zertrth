// Проба zertrth: rust-serde_json — свидетель поведения Rust на тест-векторах.
// Контракт: ../ПРОТОКОЛ.md. Проба не судит — только свидетельствует.
use serde_json::Value;
use std::fs;

fn bits(x: f64) -> String {
    format!("{:016x}", x.to_bits())
}

fn from_bits(h: &str) -> f64 {
    f64::from_bits(u64::from_str_radix(h, 16).unwrap())
}

fn klass(h: &str) -> &'static str {
    let b = u64::from_str_radix(h, 16).unwrap();
    let sign = b >> 63;
    let exp = (b >> 52) & 0x7FF;
    let mant = b & 0xFFFFFFFFFFFFF;
    if exp == 0x7FF {
        if mant == 0 {
            return if sign == 1 { "-Inf" } else { "+Inf" };
        }
        if (mant >> 51) & 1 == 1 { "qNaN" } else { "sNaN" }
    } else if exp == 0 {
        if mant == 0 {
            if sign == 1 { "-0" } else { "+0" }
        } else {
            "subnormal"
        }
    } else {
        "normal"
    }
}

fn out(v: Value) {
    println!("{}", v);
}

fn main() {
    let path = std::env::args().nth(1).unwrap_or_else(|| "../../vectors.json".into());
    let data: Value = serde_json::from_str(&fs::read_to_string(&path).expect("vectors.json"))
        .expect("json");
    out(serde_json::json!({
        "зонд": "rust-serde_json",
        "конфигурация": format!("rust {}, serde_json 1", rustc_version_runtime()),
    }));
    for v in data["векторы"].as_array().unwrap() {
        let lit = v["литерал"].as_str().unwrap();
        let vid = v["id"].as_str().unwrap();
        // S1 парсинг
        let x: f64 = match lit.parse::<f64>() {
            Ok(x) => x,
            Err(e) => {
                out(serde_json::json!({"зонд":"rust-serde_json","вектор":vid,"проба":"S1-парсинг","вход":lit,"выход":e.to_string(),"статус":"ошибка"}));
                continue;
            }
        };
        out(serde_json::json!({"зонд":"rust-serde_json","вектор":vid,"проба":"S1-парсинг","вход":lit,"выход":bits(x),"класс_выхода":klass(&bits(x)),"статус":"ok"}));
        // S2 сериализация
        let s = match serde_json::to_string(&x) {
            Ok(s) => s,
            Err(e) => {
                out(serde_json::json!({"зонд":"rust-serde_json","вектор":vid,"проба":"S2-serde_json","вход":bits(x),"выход":e.to_string(),"статус":"ошибка"}));
                continue;
            }
        };
        out(serde_json::json!({"зонд":"rust-serde_json","вектор":vid,"проба":"S2-serde_json","вход":bits(x),"выход":s,"статус":"ok"}));
        // S3 roundtrip
        match serde_json::from_str::<f64>(&s) {
            Ok(y) => out(serde_json::json!({"зонд":"rust-serde_json","вектор":vid,"проба":"S3-roundtrip","вход":bits(x),"выход":bits(y),"статус":"ok","бит_совпал":bits(x)==bits(y)})),
            Err(e) => out(serde_json::json!({"зонд":"rust-serde_json","вектор":vid,"проба":"S3-roundtrip","вход":s,"выход":e.to_string(),"статус":"ошибка"})),
        }
        // S4 сравнение (нули)
        if v["класс"].as_str().unwrap() == "+0" || v["класс"].as_str().unwrap() == "-0" {
            out(serde_json::json!({"зонд":"rust-serde_json","вектор":vid,"проба":"S4-сравнение","вход":lit,"выход":(x==0.0).to_string(),"signbit":x.is_sign_negative().to_string(),"статус":"ok"}));
        }
    }
}

fn rustc_version_runtime() -> String {
    // без лишних зависимостей: версия из env сборки
    option_env!("CARGO_PKG_RUST_VERSION").unwrap_or("stable").to_string()
}
