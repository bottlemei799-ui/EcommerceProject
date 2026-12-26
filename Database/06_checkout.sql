SET NAMES utf8mb4;
USE bookstore;
DROP PROCEDURE IF EXISTS demoCheckout;
DROP PROCEDURE IF EXISTS checkout;
DROP PROCEDURE IF EXISTS checkoutCore06;
DELIMITER //

-- 內部程序。僅由下方兩個交易入口呼叫，SQL 例外一律交由入口回滾。
CREATE PROCEDURE checkoutCore06(IN p_buyer INT, IN p_ids JSON,
                               OUT o_result VARCHAR(32), OUT o_order INT)
SQL SECURITY INVOKER
work06: BEGIN
    DECLARE v_cart INT DEFAULT NULL;
    DECLARE v_done BOOLEAN DEFAULT FALSE;
    DECLARE v_count INT DEFAULT 0;
    DECLARE v_seller INT DEFAULT NULL;
    DECLARE v_owner INT;
    DECLARE v_qty INT;
    DECLARE v_unit INT;
    DECLARE v_available INT;
    DECLARE v_listed INT;
    DECLARE v_total BIGINT DEFAULT 0;
    DECLARE selected_books CURSOR FOR
        SELECT p.sellerId,i.quantity,i.unitPrice,p.stockQuantity-p.reservedQuantity,p.isListed
        FROM cart_items i JOIN products p ON p.productId=i.productId
        WHERE i.cartId=v_cart AND JSON_CONTAINS(p_ids,CAST(i.productId AS JSON))
        ORDER BY i.productId FOR UPDATE;
    DECLARE CONTINUE HANDLER FOR NOT FOUND SET v_done=TRUE;

    SET o_order=NULL, o_result='InvalidSelection';
    IF p_ids IS NULL OR JSON_TYPE(p_ids)<>'ARRAY' THEN LEAVE work06; END IF;
    IF JSON_LENGTH(p_ids)=0 THEN
        SET o_result='EmptySelection';
        LEAVE work06;
    END IF;
    SELECT cartId INTO v_cart FROM carts WHERE buyerId=p_buyer FOR UPDATE;
    IF v_cart IS NULL THEN
        SET o_result='EmptyCart';
        LEAVE work06;
    END IF;

    -- 依商品編號鎖定所選明細和商品，先檢查整批再寫入。
    OPEN selected_books;
    scan06: LOOP
        FETCH selected_books INTO v_owner,v_qty,v_unit,v_available,v_listed;
        IF v_done THEN LEAVE scan06; END IF;
        IF v_listed=0 THEN
            SET o_result='Unlisted';
            LEAVE scan06;
        ELSEIF v_qty>v_available THEN
            SET o_result='InsufficientStock';
            LEAVE scan06;
        ELSEIF v_seller IS NOT NULL AND v_seller<>v_owner THEN
            SET o_result='MixedSellers';
            LEAVE scan06;
        END IF;
        SET v_seller=v_owner, v_count=v_count+1, v_total=v_total+v_qty*v_unit;
    END LOOP;
    CLOSE selected_books;
    IF o_result<>'InvalidSelection' OR v_count<>JSON_LENGTH(p_ids) THEN LEAVE work06; END IF;

    -- 保留不扣實際庫存。若任何一項不符，外層交易回滾全部變更。
    UPDATE products p JOIN cart_items i ON i.productId=p.productId
    SET p.reservedQuantity=p.reservedQuantity+i.quantity
    WHERE i.cartId=v_cart AND JSON_CONTAINS(p_ids,CAST(i.productId AS JSON))
      AND p.sellerId=v_seller AND p.isListed=1
      AND i.quantity<=p.stockQuantity-p.reservedQuantity;
    IF ROW_COUNT()<>v_count THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Reservation changed. Retry checkout.';
    END IF;

    INSERT INTO orders(buyerId,sellerId,totalAmount,status)
    VALUES(p_buyer,v_seller,v_total,'PendingPayment');
    SET o_order=LAST_INSERT_ID();
    INSERT INTO order_items(orderId,sellerId,productId,productNameSnapshot,quantity,unitPrice)
    SELECT o_order,v_seller,i.productId,p.name,i.quantity,i.unitPrice
    FROM cart_items i JOIN products p ON p.productId=i.productId
    WHERE i.cartId=v_cart AND JSON_CONTAINS(p_ids,CAST(i.productId AS JSON))
    ORDER BY i.productId;
    IF ROW_COUNT()<>v_count THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Order item count mismatch.';
    END IF;
    DELETE FROM cart_items WHERE cartId=v_cart AND JSON_CONTAINS(p_ids,CAST(productId AS JSON));
    IF ROW_COUNT()<>v_count THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Cart item count mismatch.';
    END IF;
    SET o_result='Success';
END//

CREATE PROCEDURE checkout(IN p_buyer INT, IN p_ids JSON)
SQL SECURITY INVOKER
BEGIN
    DECLARE v_result VARCHAR(32);
    DECLARE v_order INT;
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    START TRANSACTION;
    CALL checkoutCore06(p_buyer,p_ids,v_result,v_order);
    IF v_result='Success' THEN COMMIT; ELSE ROLLBACK; END IF;
    SELECT v_result AS result,v_order AS orderId;
END//

CREATE PROCEDURE demoCheckout()
SQL SECURITY INVOKER
BEGIN
    DECLARE v_result VARCHAR(32);
    DECLARE v_order INT;
    DECLARE v_before INT;
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    START TRANSACTION;
    IF NOT EXISTS(SELECT 1 FROM buyers WHERE buyerId=3 AND username='buyer01')
       OR EXISTS(SELECT 1 FROM carts c JOIN cart_items i ON c.cartId=i.cartId WHERE c.buyerId=3)
       OR (SELECT COUNT(*) FROM products WHERE productId IN (101,102,103)
           AND isListed=1 AND reservedQuantity=0 AND stockQuantity>=2)<>3 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Demo requires buyer01, empty cart and available seed books 101-103.';
    END IF;
    SELECT COUNT(*) INTO v_before FROM orders WHERE buyerId=3;
    CALL addToCart(3,101,2);
    CALL addToCart(3,102,1);
    CALL addToCart(3,103,1);

    CALL checkoutCore06(3,JSON_ARRAY(101,103),v_result,v_order);
    SELECT '101 + 103' AS selectionInfo,v_result AS result,v_order AS orderId;
    IF v_result<>'MixedSellers' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Expected MixedSellers.';
    END IF;

    -- 買家加書後庫存變動。測試後立即還原測試用的變動。
    SAVEPOINT before_shortage;
    UPDATE products SET stockQuantity=0 WHERE productId=102;
    CALL checkoutCore06(3,JSON_ARRAY(101,102),v_result,v_order);
    SELECT 'Stock test' AS phase,v_result AS result,v_order AS orderId,
           (SELECT SUM(reservedQuantity) FROM products WHERE productId IN (101,102,103)) AS heldAfterFailure;
    IF v_result<>'InsufficientStock' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Expected InsufficientStock.';
    END IF;
    ROLLBACK TO SAVEPOINT before_shortage;

    CALL checkoutCore06(3,JSON_ARRAY(101,102),v_result,v_order);
    IF v_result<>'Success' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Checkout test failed.';
    END IF;
    SELECT v_result AS result,orderId,buyerId,sellerId,totalAmount,status FROM orders WHERE orderId=v_order;
    SELECT productId,productNameSnapshot,quantity,unitPrice,quantity*unitPrice AS subtotal
    FROM order_items WHERE orderId=v_order ORDER BY productId;
    SELECT productId,name,stockQuantity,reservedQuantity,stockQuantity-reservedQuantity AS availableStock
    FROM products WHERE productId IN (101,102,103) ORDER BY productId;
    CALL getCart(3);
    ROLLBACK;
    SELECT 'Restored' AS phase,
           (SELECT COUNT(*) FROM orders WHERE buyerId=3)-v_before AS newOrders,
           (SELECT COUNT(*) FROM carts c JOIN cart_items i ON c.cartId=i.cartId WHERE c.buyerId=3) AS cartLines,
           (SELECT SUM(reservedQuantity) FROM products WHERE productId IN (101,102,103)) AS heldBooks;
END//
DELIMITER ;
SELECT '06_checkout loaded' AS result;
