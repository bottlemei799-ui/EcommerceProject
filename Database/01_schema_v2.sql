-- 線上書局 | MySQL 8.4 | 01 建立資料表 | EcommerceProject(2).zip
-- 不刪除資料。IF NOT EXISTS 只會略過已有的表，不會變更舊結構。
SET NAMES utf8mb4;
USE bookstore;
-- 僅適用於空白資料庫。帳號按角色區分，使用二進位定序區分英文大小寫。
-- 第三方登入的訂單只存在於該次登入，不寫入這組永久資料表。

CREATE TABLE IF NOT EXISTS buyers (
    buyerId INT PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_bin NOT NULL UNIQUE,
    passwordHash VARCHAR(255) NOT NULL,
    fullName VARCHAR(100) NOT NULL,
    email VARCHAR(254) NOT NULL,
    phone VARCHAR(32) NOT NULL,
    createdAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS sellers (
    sellerId INT PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_bin NOT NULL UNIQUE,
    passwordHash VARCHAR(255) NOT NULL,
    -- 依賣家註冊順序分配 demo_books、books_2，其餘未分配者為 NULL。
    storeKey VARCHAR(64) UNIQUE,
    storeName VARCHAR(150) NOT NULL,
    email VARCHAR(254) NOT NULL,
    phone VARCHAR(32) NOT NULL,
    createdAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 可購買數量 = stockQuantity - reservedQuantity
CREATE TABLE IF NOT EXISTS products (
    productId INT PRIMARY KEY AUTO_INCREMENT,
    sellerId INT NOT NULL,
    name VARCHAR(255) NOT NULL,
    author VARCHAR(150) NOT NULL,
    category VARCHAR(80) NOT NULL,
    description TEXT,
    price INT NOT NULL,
    stockQuantity INT NOT NULL DEFAULT 0,
    soldQuantity INT NOT NULL DEFAULT 0,
    reservedQuantity INT NOT NULL DEFAULT 0,
    isListed BOOLEAN NOT NULL DEFAULT TRUE,
    createdAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    UNIQUE (productId, sellerId),
    FOREIGN KEY (sellerId) REFERENCES sellers(sellerId),
    CHECK (price > 0),
    CHECK (soldQuantity >= 0),
    CHECK (stockQuantity BETWEEN 0 AND 100),
    CHECK (reservedQuantity BETWEEN 0 AND stockQuantity),
    CHECK (isListed IN (0,1))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS carts (
    cartId INT PRIMARY KEY AUTO_INCREMENT,
    buyerId INT NOT NULL UNIQUE,
    createdAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (buyerId) REFERENCES buyers(buyerId)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 可放不同賣家的書。結帳時由呼叫端傳入本次勾選的 productId 集合，並限定目前買家的購物車。
CREATE TABLE IF NOT EXISTS cart_items (
    cartItemId INT PRIMARY KEY AUTO_INCREMENT,
    cartId INT NOT NULL,
    productId INT NOT NULL,
    quantity INT NOT NULL,
    unitPrice INT NOT NULL,
    UNIQUE (cartId, productId),
    FOREIGN KEY (cartId) REFERENCES carts(cartId) ON DELETE CASCADE,
    FOREIGN KEY (productId) REFERENCES products(productId),
    CHECK (quantity BETWEEN 1 AND 100),
    CHECK (unitPrice > 0)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS orders (
    orderId INT PRIMARY KEY AUTO_INCREMENT,
    buyerId INT NOT NULL,
    sellerId INT NOT NULL,
    totalAmount INT NOT NULL DEFAULT 0,
    status VARCHAR(24) NOT NULL DEFAULT 'PendingPayment',
    createdAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    UNIQUE (orderId, sellerId),
    FOREIGN KEY (buyerId) REFERENCES buyers(buyerId),
    FOREIGN KEY (sellerId) REFERENCES sellers(sellerId),
    CHECK (totalAmount >= 0),
    CHECK (status IN ('PendingPayment','Paid','Cancelled','Shipped'))
) ENGINE=InnoDB AUTO_INCREMENT=1001 DEFAULT CHARSET=utf8mb4;

-- 兩組複合外鍵共用 sellerId，強制商品與訂單屬於同一賣家。
CREATE TABLE IF NOT EXISTS order_items (
    orderItemId INT PRIMARY KEY AUTO_INCREMENT,
    orderId INT NOT NULL,
    sellerId INT NOT NULL,
    productId INT NOT NULL,
    productNameSnapshot VARCHAR(255) NOT NULL,
    quantity INT NOT NULL,
    unitPrice INT NOT NULL,
    UNIQUE (orderId, productId),
    FOREIGN KEY (orderId, sellerId) REFERENCES orders(orderId, sellerId),
    FOREIGN KEY (productId, sellerId) REFERENCES products(productId, sellerId),
    CHECK (quantity BETWEEN 1 AND 100),
    CHECK (unitPrice > 0)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 每張訂單最多一筆付款結果。付款失敗後取消訂單。
CREATE TABLE IF NOT EXISTS payments (
    paymentId INT PRIMARY KEY,
    orderId INT NOT NULL UNIQUE,
    amount INT NOT NULL,
    paymentMethod VARCHAR(50) NOT NULL DEFAULT 'Simulation',
    transactionId VARCHAR(100) UNIQUE,
    status VARCHAR(20) NOT NULL,
    paidAt DATETIME,
    FOREIGN KEY (orderId) REFERENCES orders(orderId),
    CHECK (paymentId = orderId),
    CHECK (amount > 0),
    CHECK ((status = 'Success' AND paidAt IS NOT NULL AND transactionId IS NOT NULL
            AND transactionId = CONCAT('SIM-', orderId))
        OR (status = 'Failed' AND paidAt IS NULL AND transactionId IS NULL))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 出貨時才建立紀錄，一張訂單對應一個包裹。
CREATE TABLE IF NOT EXISTS shipments (
    shipmentId INT PRIMARY KEY,
    orderId INT NOT NULL UNIQUE,
    trackingNumber VARCHAR(100) NOT NULL UNIQUE,
    status VARCHAR(20) NOT NULL DEFAULT 'Shipped',
    createdAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    shippedAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (orderId) REFERENCES orders(orderId),
    CHECK (status = 'Shipped'),
    CHECK (shipmentId = orderId),
    CHECK (trackingNumber = CONCAT('SHIP-', orderId)),
    CHECK (shippedAt >= createdAt)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

SHOW TABLES;
