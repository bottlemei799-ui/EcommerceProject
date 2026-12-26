SET NAMES utf8mb4;
USE bookstore;

DROP PROCEDURE IF EXISTS demoProducts;
DROP PROCEDURE IF EXISTS searchProducts;
DROP PROCEDURE IF EXISTS viewProducts;
DROP PROCEDURE IF EXISTS updateStock;
DROP PROCEDURE IF EXISTS listProduct;
DROP PROCEDURE IF EXISTS unlistProduct;
DROP PROCEDURE IF EXISTS changeBook04;

DELIMITER //
-- 買家與訪客可看到上架中的售罄書。空字串列出所有上架書籍。
CREATE PROCEDURE searchProducts(IN p_keyword TEXT CHARACTER SET utf8mb4)
SQL SECURITY INVOKER
BEGIN
    DECLARE v_key TEXT CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_bin;
    SET v_key = LOWER(COALESCE(p_keyword,''));
    SELECT p.productId, p.name, p.author, p.category, s.storeName, p.price,
           p.stockQuantity-p.reservedQuantity AS availableStock
    FROM products p JOIN sellers s ON s.sellerId=p.sellerId
    WHERE p.isListed=1 AND (
        v_key='' OR LOCATE(v_key COLLATE utf8mb4_0900_bin,LOWER(p.name))>0
        OR LOCATE(v_key COLLATE utf8mb4_0900_bin,LOWER(s.storeName))>0
        OR LOCATE(v_key COLLATE utf8mb4_0900_bin,LOWER(CONCAT_WS('|',p.category,p.author,p.description)))>0)
    ORDER BY p.productId;
END//

CREATE PROCEDURE viewProducts(IN p_seller INT)
SQL SECURITY INVOKER
BEGIN
    SELECT productId,name,author,price,stockQuantity,reservedQuantity,
           stockQuantity-reservedQuantity AS availableStock,
           CASE WHEN isListed=0 THEN '已下架'
                WHEN stockQuantity=reservedQuantity THEN '售罄'
                ELSE '上架中' END AS listingStatus
    FROM products WHERE sellerId=p_seller ORDER BY productId;
END//

-- 新庫存為調整後的實際總數。UPDATE 同時限制店家及保留量。
CREATE PROCEDURE changeBook04(IN p_seller INT, IN p_id INT,
                              IN p_action VARCHAR(12), IN p_qty INT)
SQL SECURITY INVOKER
BEGIN
    DECLARE v_result VARCHAR(24) DEFAULT 'Success';
    IF NOT EXISTS (SELECT 1 FROM products WHERE productId=p_id AND sellerId=p_seller) THEN
        SET v_result='NotAllowed';
    ELSEIF p_action='Stock' THEN
        UPDATE products SET stockQuantity=p_qty
        WHERE productId=p_id AND sellerId=p_seller AND p_qty BETWEEN reservedQuantity AND 100;
        IF ROW_COUNT()=0 AND NOT EXISTS (
            SELECT 1 FROM products WHERE productId=p_id AND sellerId=p_seller AND stockQuantity=p_qty
        ) THEN
            SET v_result='InvalidStock';
        END IF;
    ELSEIF p_action IN ('List','Unlist') THEN
        UPDATE products SET isListed=IF(p_action='List',1,0)
        WHERE productId=p_id AND sellerId=p_seller;
    ELSE
        SET v_result='InvalidAction';
    END IF;
    SELECT p_seller AS sellerId,p_id AS productId,p_action AS operationName,
           p_qty AS requestedStock,v_result AS result;
END//

CREATE PROCEDURE updateStock(IN p_seller INT, IN p_id INT, IN p_qty INT)
SQL SECURITY INVOKER
BEGIN
    CALL changeBook04(p_seller,p_id,'Stock',p_qty);
END//

CREATE PROCEDURE listProduct(IN p_seller INT, IN p_id INT)
SQL SECURITY INVOKER
BEGIN
    CALL changeBook04(p_seller,p_id,'List',NULL);
END//

CREATE PROCEDURE unlistProduct(IN p_seller INT, IN p_id INT)
SQL SECURITY INVOKER
BEGIN
    CALL changeBook04(p_seller,p_id,'Unlist',NULL);
END//

-- 單獨執行 CALL demoProducts(); 測試用的保留量只在此交易內存在。
CREATE PROCEDURE demoProducts()
SQL SECURITY INVOKER
BEGIN
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    START TRANSACTION;
    SELECT 'Before' AS phase,productId,name,stockQuantity,reservedQuantity,isListed
    FROM products WHERE productId=101 FOR UPDATE;
    IF NOT EXISTS (SELECT 1 FROM products WHERE productId=101 AND sellerId=1
                   AND reservedQuantity=0 AND isListed=1) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Demo needs listed book 101 from seller 1 with no reservations.';
    END IF;
    CALL updateStock(1,101,12);
    CALL updateStock(2,101,20);
    CALL updateStock(1,101,101);
    UPDATE products SET reservedQuantity=2 WHERE productId=101;
    CALL updateStock(1,101,1);
    SELECT 'Reserved' AS phase,productId,stockQuantity,reservedQuantity,
           stockQuantity-reservedQuantity AS availableStock
    FROM products WHERE productId=101;
    CALL unlistProduct(1,101);
    SELECT 'Hidden' AS phase,productId,name,isListed FROM products WHERE productId=101;
    CALL searchProducts('海霧郵局');
    CALL listProduct(1,101);
    CALL searchProducts('海霧郵局');
    ROLLBACK;
    SELECT 'Restored' AS phase,productId,name,stockQuantity,reservedQuantity,isListed
    FROM products WHERE productId=101;
END//
DELIMITER ;

-- 報告用查詢，檢查兩家書店與售罄書籍。
CALL searchProducts('海霧郵局');
CALL searchProducts('星光的旅程');
