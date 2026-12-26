SET NAMES utf8mb4;
USE bookstore;
DROP PROCEDURE IF EXISTS demoPayment;
DROP PROCEDURE IF EXISTS pay;
DROP PROCEDURE IF EXISTS paymentCore07;
DELIMITER //

-- 只供交易入口呼叫，SQL 例外由外層統一回滾。
CREATE PROCEDURE paymentCore07(IN p_buyer INT, IN p_order INT, IN p_success BOOLEAN,
                               OUT o_result VARCHAR(24))
SQL SECURITY INVOKER
payment07: BEGIN
    DECLARE v_status VARCHAR(24) DEFAULT NULL;
    DECLARE v_amount INT;
    DECLARE v_count INT;
    DECLARE v_total BIGINT;
    DECLARE CONTINUE HANDLER FOR NOT FOUND SET v_status=NULL;

    SET o_result='NotAllowed';
    IF p_success IS NULL OR p_success NOT IN (0,1) THEN LEAVE payment07; END IF;
    SELECT status,totalAmount INTO v_status,v_amount
    FROM orders WHERE orderId=p_order AND buyerId=p_buyer FOR UPDATE;
    IF v_status IS NULL OR v_status<>'PendingPayment' OR v_amount<=0
       OR EXISTS(SELECT 1 FROM payments WHERE orderId=p_order) THEN
        LEAVE payment07;
    END IF;
    SELECT COUNT(*),SUM(quantity*unitPrice) INTO v_count,v_total
    FROM order_items WHERE orderId=p_order;
    IF v_count=0 OR v_total<>v_amount THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Invalid order details. Payment rolled back.';
    END IF;

    -- 兩條分支都移除本單的保留量。只有成功才扣實際庫存、增加已售量。
    UPDATE products p JOIN order_items i ON i.productId=p.productId
    SET p.reservedQuantity=p.reservedQuantity-i.quantity,
        p.stockQuantity=p.stockQuantity-IF(p_success=1,i.quantity,0),
        p.soldQuantity=p.soldQuantity+IF(p_success=1,i.quantity,0)
    WHERE i.orderId=p_order AND p.reservedQuantity>=i.quantity AND p.stockQuantity>=i.quantity;
    IF ROW_COUNT()<>v_count THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Reservation mismatch. Payment rolled back.';
    END IF;

    SET o_result=IF(p_success=1,'Success','Failed');
    INSERT INTO payments(paymentId,orderId,amount,paymentMethod,transactionId,status,paidAt)
    VALUES(p_order,p_order,v_amount,'Simulation',IF(p_success=1,CONCAT('SIM-',p_order),NULL),
           o_result,IF(p_success=1,CURRENT_TIMESTAMP,NULL));
    UPDATE orders SET status=IF(p_success=1,'Paid','Cancelled') WHERE orderId=p_order;
END//

CREATE PROCEDURE pay(IN p_buyer INT, IN p_order INT, IN p_success BOOLEAN)
SQL SECURITY INVOKER
BEGIN
    DECLARE v_result VARCHAR(24);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    START TRANSACTION;
    CALL paymentCore07(p_buyer,p_order,p_success,v_result);
    -- Failed 是已完成的失敗紀錄，須保存取消及釋放庫存的結果。
    IF v_result IN ('Success','Failed') THEN COMMIT; ELSE ROLLBACK; END IF;
    SELECT p_order AS orderId,v_result AS result;
END//

CREATE PROCEDURE demoPayment()
SQL SECURITY INVOKER
BEGIN
    DECLARE v_case INT DEFAULT 0;
    DECLARE v_order INT;
    DECLARE v_failed INT;
    DECLARE v_result VARCHAR(32);
    DECLARE v_repeat VARCHAR(32);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    START TRANSACTION;
    IF NOT EXISTS(SELECT 1 FROM buyers WHERE buyerId=3 AND username='buyer01')
       OR EXISTS(SELECT 1 FROM carts c JOIN cart_items i ON i.cartId=c.cartId WHERE c.buyerId=3)
       OR (SELECT COUNT(*) FROM products WHERE sellerId=1 AND isListed=1 AND reservedQuantity=0
           AND ((productId=101 AND stockQuantity>=2) OR (productId=102 AND stockQuantity>=1)))<>2 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Demo needs buyer01, empty cart and available books 101 and 102 without holds.';
    END IF;
    SELECT 'Before' AS phase, productId,name,stockQuantity,reservedQuantity,soldQuantity
    FROM products WHERE productId IN (101,102) ORDER BY productId FOR UPDATE;

    WHILE v_case<=1 DO
        CALL addToCart(3,101,2);
        CALL addToCart(3,102,1);
        CALL checkoutCore06(3,JSON_ARRAY(101,102),v_result,v_order);
        IF v_result<>'Success' OR v_order IS NULL THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Could not create test order.';
        END IF;
        SELECT o.orderId,o.status,p.productId,p.stockQuantity,p.reservedQuantity,
               p.stockQuantity-p.reservedQuantity AS availableStock
        FROM orders o JOIN order_items i ON i.orderId=o.orderId JOIN products p ON p.productId=i.productId
        WHERE o.orderId=v_order ORDER BY p.productId;

        CALL paymentCore07(2,v_order,TRUE,v_result);
        IF v_result<>'NotAllowed' THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Wrong buyer was not blocked.';
        END IF;
        SELECT v_order AS orderId,'OtherBuyer' AS testCase,v_result AS result;

        CALL paymentCore07(3,v_order,v_case,v_result);
        IF v_result<>IF(v_case=1,'Success','Failed') THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Unexpected payment result.';
        END IF;
        IF v_case=0 THEN SET v_failed=v_order; END IF;
        CALL paymentCore07(3,v_order,TRUE,v_repeat);
        IF v_repeat<>'NotAllowed' THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Repeat payment was not blocked.';
        END IF;
        SELECT o.orderId,o.status AS orderStatus,t.amount,t.status AS paymentStatus,
               t.transactionId,t.paidAt,v_repeat AS repeatResult
        FROM orders o JOIN payments t ON t.orderId=o.orderId WHERE o.orderId=v_order;
        SELECT v_result AS result,productId,name,stockQuantity,reservedQuantity,soldQuantity,
               stockQuantity-reservedQuantity AS availableStock
        FROM products WHERE productId IN (101,102) ORDER BY productId;
        SET v_case=v_case+1;
    END WHILE;
    ROLLBACK;
    SELECT 'Restored' AS phase,
        (SELECT COUNT(*) FROM orders WHERE orderId IN (v_failed,v_order)) AS testOrders,
        (SELECT COUNT(*) FROM payments WHERE orderId IN (v_failed,v_order)) AS testPayments,
        (SELECT COUNT(*) FROM carts c JOIN cart_items i ON i.cartId=c.cartId WHERE c.buyerId=3) AS cartLines;
    SELECT productId,name,stockQuantity,reservedQuantity,soldQuantity
    FROM products WHERE productId IN (101,102) ORDER BY productId;
END//
DELIMITER ;
SELECT '07_payment loaded' AS result;
