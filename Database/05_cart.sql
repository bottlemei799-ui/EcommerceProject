SET NAMES utf8mb4;
USE bookstore;
DROP PROCEDURE IF EXISTS demoCart;
DROP PROCEDURE IF EXISTS previewCart;
DROP PROCEDURE IF EXISTS getCart;
DROP PROCEDURE IF EXISTS removeCartItem;
DROP PROCEDURE IF EXISTS updateCartItem;
DROP PROCEDURE IF EXISTS addToCart;
DROP PROCEDURE IF EXISTS changeCart05;

DELIMITER //
CREATE PROCEDURE changeCart05(IN p_buyer INT, IN p_book INT, IN p_qty INT, IN p_op VARCHAR(10))
SQL SECURITY INVOKER
main_block: BEGIN
    DECLARE v_cart INT DEFAULT NULL;
    DECLARE v_old INT DEFAULT 0;
    DECLARE v_new INT;
    DECLARE v_price INT;
    DECLARE v_available INT;
    DECLARE v_listed INT;
    DECLARE v_status VARCHAR(32) DEFAULT 'Success';

    SELECT MAX(cartId) INTO v_cart FROM carts WHERE buyerId=p_buyer;
    SELECT COALESCE(MAX(quantity),0) INTO v_old FROM cart_items
    WHERE cartId=v_cart AND productId=p_book;

    IF NOT EXISTS(SELECT 1 FROM buyers WHERE buyerId=p_buyer) THEN
        SET v_status='BuyerNotFound';
    ELSEIF p_op='Remove' THEN
        DELETE FROM cart_items WHERE cartId=v_cart AND productId=p_book;
        IF ROW_COUNT()=0 THEN SET v_status='ItemNotFound'; END IF;
    ELSEIF p_op IS NULL OR p_op NOT IN ('Add','Update') THEN
        SET v_status='InvalidAction';
    ELSEIF p_qty IS NULL OR p_qty<1 THEN
        SET v_status='InvalidQuantity';
    ELSEIF p_op='Update' AND v_old=0 THEN
        SET v_status='ItemNotFound';
    ELSE
        SELECT MAX(price),MAX(stockQuantity-reservedQuantity),MAX(isListed)
        INTO v_price,v_available,v_listed FROM products WHERE productId=p_book;
        IF v_price IS NULL THEN
            SET v_status='ProductNotFound';
        ELSEIF v_listed=0 THEN
            SET v_status='Unlisted';
        ELSEIF p_qty > v_available - IF(p_op='Add',v_old,0) THEN
            SET v_status='InsufficientStock';
        ELSE
            SET v_new=p_qty+IF(p_op='Add',v_old,0);
            IF v_cart IS NULL THEN
                INSERT INTO carts(buyerId) VALUES(p_buyer);
                SET v_cart=LAST_INSERT_ID();
            END IF;
            IF v_old=0 THEN
                INSERT INTO cart_items(cartId,productId,quantity,unitPrice)
                VALUES(v_cart,p_book,v_new,v_price);
            ELSE
                -- 保留首次加入時的單價，避免覆寫其他連線剛剛異動的數量。
                UPDATE cart_items SET quantity=v_new
                WHERE cartId=v_cart AND productId=p_book AND quantity=v_old;
                IF ROW_COUNT()=0 AND v_new<>v_old THEN SET v_status='Retry'; END IF;
            END IF;
        END IF;
    END IF;
    SELECT p_op AS actionName,p_book AS productId,p_qty AS requestedQty,v_status AS result,
           COALESCE(MAX(quantity),0) AS cartQty FROM cart_items
    WHERE cartId=v_cart AND productId=p_book;
END//

CREATE PROCEDURE addToCart(IN p_buyer INT, IN p_book INT, IN p_qty INT)
SQL SECURITY INVOKER
BEGIN
    CALL changeCart05(p_buyer,p_book,p_qty,'Add');
END//

CREATE PROCEDURE updateCartItem(IN p_buyer INT, IN p_book INT, IN p_qty INT)
SQL SECURITY INVOKER
BEGIN
    CALL changeCart05(p_buyer,p_book,p_qty,'Update');
END//

CREATE PROCEDURE removeCartItem(IN p_buyer INT, IN p_book INT)
SQL SECURITY INVOKER
BEGIN
    CALL changeCart05(p_buyer,p_book,NULL,'Remove');
END//

CREATE PROCEDURE getCart(IN p_buyer INT)
SQL SECURITY INVOKER
BEGIN
    SELECT i.productId,p.name,s.storeName,i.unitPrice,i.quantity,i.quantity*i.unitPrice AS subtotal
    FROM carts c JOIN cart_items i ON i.cartId=c.cartId
    JOIN products p ON p.productId=i.productId JOIN sellers s ON s.sellerId=p.sellerId
    WHERE c.buyerId=p_buyer ORDER BY i.cartItemId;
    SELECT COUNT(*) AS lineCount,COALESCE(SUM(i.quantity),0) AS bookCount,
           COALESCE(SUM(i.quantity*i.unitPrice),0) AS totalAmount
    FROM carts c JOIN cart_items i ON i.cartId=c.cartId WHERE c.buyerId=p_buyer;
END//

-- 傳入商品編號陣列，例 JSON_ARRAY(101,102)。只預覽，不保留庫存或建立訂單。
CREATE PROCEDURE previewCart(IN p_buyer INT, IN p_ids JSON)
SQL SECURITY INVOKER
BEGIN
    IF p_ids IS NULL OR JSON_TYPE(p_ids)<>'ARRAY' OR JSON_LENGTH(p_ids)=0 THEN
        SELECT 'EmptySelection' AS result;
    ELSE
        SELECT p_ids AS selectedIds,COUNT(*) AS lineCount,
               COALESCE(SUM(i.quantity*i.unitPrice),0) AS selectedAmount,
               CASE WHEN COUNT(*)<>JSON_LENGTH(p_ids) THEN 'InvalidSelection'
                    WHEN COUNT(DISTINCT p.sellerId)>1 THEN 'MixedSellers'
                    WHEN MIN(p.isListed)=0 THEN 'Unlisted'
                    WHEN MAX(i.quantity-(p.stockQuantity-p.reservedQuantity))>0 THEN 'InsufficientStock'
                    ELSE 'Ready' END AS result
        FROM carts c JOIN cart_items i ON i.cartId=c.cartId
        JOIN products p ON p.productId=i.productId
        WHERE c.buyerId=p_buyer AND JSON_CONTAINS(p_ids,CAST(i.productId AS JSON));
    END IF;
END//

CREATE PROCEDURE demoCart()
SQL SECURITY INVOKER
BEGIN
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    START TRANSACTION;
    IF NOT EXISTS(SELECT 1 FROM buyers WHERE buyerId=3 AND username='buyer01')
       OR EXISTS(SELECT 1 FROM carts c JOIN cart_items i ON c.cartId=i.cartId WHERE c.buyerId=3) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Demo requires buyer01 (ID 3) with an empty cart. No items changed.';
    END IF;
    CALL addToCart(3,101,1);
    CALL addToCart(3,101,1);
    CALL addToCart(3,102,1);
    CALL addToCart(3,103,1);
    CALL getCart(3);
    CALL addToCart(3,107,1);
    CALL addToCart(3,101,7);
    CALL updateCartItem(3,101,0);
    CALL previewCart(3,JSON_ARRAY(101,103));
    CALL previewCart(3,JSON_ARRAY(101,102));
    CALL previewCart(3,JSON_ARRAY(103));
    CALL updateCartItem(3,101,1);
    CALL removeCartItem(3,102);
    CALL getCart(3);
    ROLLBACK;
    SELECT 'Restored' AS phase,COUNT(*) AS remainingLines
    FROM carts c JOIN cart_items i ON c.cartId=i.cartId WHERE c.buyerId=3;
END//
DELIMITER ;
SELECT '05_cart loaded' AS result;
