SET NAMES utf8mb4;
USE bookstore;
DROP PROCEDURE IF EXISTS demoShipment;
DROP PROCEDURE IF EXISTS shipOrder;
DROP PROCEDURE IF EXISTS shipmentCore08;
DELIMITER //

-- 內部程序，只在外層交易中呼叫。更新與建立出貨紀錄任一步失敗都由入口回滾。
CREATE PROCEDURE shipmentCore08(IN p_seller INT, IN p_order INT,
                                OUT o_result VARCHAR(24), OUT o_tracking VARCHAR(100))
SQL SECURITY INVOKER
ship08: BEGIN
    SET o_result='NotAllowed', o_tracking=NULL;
    -- 條件更新鎖定訂單，同一訂單只有第一次能從 Paid 轉為 Shipped。
    UPDATE orders o JOIN payments t ON t.orderId=o.orderId
    LEFT JOIN shipments s ON s.orderId=o.orderId
    SET o.status='Shipped'
    WHERE o.orderId=p_order AND o.sellerId=p_seller AND o.status='Paid'
      AND t.status='Success' AND t.amount=o.totalAmount AND s.orderId IS NULL;
    IF ROW_COUNT()<>1 THEN LEAVE ship08; END IF;

    SET o_tracking=CONCAT('SHIP-',p_order);
    INSERT INTO shipments(shipmentId,orderId,trackingNumber,status,createdAt,shippedAt)
    VALUES(p_order,p_order,o_tracking,'Shipped',CURRENT_TIMESTAMP,CURRENT_TIMESTAMP);
    SET o_result='Success';
END//

CREATE PROCEDURE shipOrder(IN p_seller INT, IN p_order INT)
SQL SECURITY INVOKER
BEGIN
    DECLARE v_result VARCHAR(24);
    DECLARE v_tracking VARCHAR(100);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    START TRANSACTION;
    CALL shipmentCore08(p_seller,p_order,v_result,v_tracking);
    IF v_result='Success' THEN COMMIT; ELSE ROLLBACK; END IF;
    SELECT p_order AS orderId,v_result AS shipmentResult,v_tracking AS trackingNumber;
END//

CREATE PROCEDURE demoShipment()
SQL SECURITY INVOKER
BEGIN
    DECLARE v_result VARCHAR(32);
    DECLARE v_order INT;
    DECLARE v_cancel INT;
    DECLARE v_tracking VARCHAR(100);
    DECLARE v_pending VARCHAR(24);
    DECLARE v_cancelled VARCHAR(24);
    DECLARE v_other VARCHAR(24);
    DECLARE v_repeat VARCHAR(24);
    DECLARE v_stock101 INT;
    DECLARE v_stock102 INT;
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
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Demo requires buyer01 with empty cart and available books 101 and 102 without holds.';
    END IF;
    SELECT stockQuantity INTO v_stock101 FROM products WHERE productId=101 FOR UPDATE;
    SELECT stockQuantity INTO v_stock102 FROM products WHERE productId=102 FOR UPDATE;

    -- 第一筆先嘗試未付款出貨，再測試取消後出貨。
    CALL addToCart(3,101,1);
    CALL checkoutCore06(3,JSON_ARRAY(101),v_result,v_cancel);
    IF v_result<>'Success' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='First checkout failed.'; END IF;
    CALL shipmentCore08(1,v_cancel,v_pending,v_tracking);
    CALL paymentCore07(3,v_cancel,FALSE,v_result);
    IF v_result<>'Failed' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Cancellation test failed.'; END IF;
    CALL shipmentCore08(1,v_cancel,v_cancelled,v_tracking);

    -- 第二筆用與 06、07 相同的書籍。先測試其他賣家，再由原賣家出貨。
    CALL addToCart(3,101,2);
    CALL addToCart(3,102,1);
    CALL checkoutCore06(3,JSON_ARRAY(101,102),v_result,v_order);
    IF v_result<>'Success' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Second checkout failed.'; END IF;
    CALL paymentCore07(3,v_order,TRUE,v_result);
    IF v_result<>'Success' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Payment test failed.'; END IF;
    CALL shipmentCore08(2,v_order,v_other,v_tracking);
    CALL shipmentCore08(1,v_order,v_result,v_tracking);
    CALL shipmentCore08(1,v_order,v_repeat,v_tracking);

    SELECT v_cancel AS orderId,'PendingPayment' AS testCase,v_pending AS shipmentResult
    UNION ALL SELECT v_cancel,'Cancelled',v_cancelled
    UNION ALL SELECT v_order,'OtherSeller',v_other
    UNION ALL SELECT v_order,'Paid',v_result
    UNION ALL SELECT v_order,'Repeat',v_repeat;

    IF v_pending<>'NotAllowed' OR v_cancelled<>'NotAllowed' OR v_other<>'NotAllowed'
       OR v_result<>'Success' OR v_repeat<>'NotAllowed'
       OR EXISTS(SELECT 1 FROM shipments WHERE orderId=v_cancel)
       OR NOT EXISTS(SELECT 1 FROM orders o JOIN shipments s ON s.orderId=o.orderId
                     WHERE o.orderId=v_order AND o.status='Shipped' AND s.status='Shipped'
                       AND s.trackingNumber=CONCAT('SHIP-',v_order))
       OR (SELECT stockQuantity FROM products WHERE productId=101)<>v_stock101-2
       OR (SELECT stockQuantity FROM products WHERE productId=102)<>v_stock102-1 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Shipment validation failed. Changes rolled back.';
    END IF;

    SELECT o.orderId,o.sellerId,o.totalAmount,t.status AS paymentStatus,o.status AS orderStatus,
           s.status AS shipmentStatus,s.trackingNumber
    FROM orders o JOIN payments t ON t.orderId=o.orderId LEFT JOIN shipments s ON s.orderId=o.orderId
    WHERE o.orderId IN (v_cancel,v_order) ORDER BY o.orderId;
    SELECT shipmentId,trackingNumber,createdAt,shippedAt FROM shipments WHERE orderId=v_order;
    SELECT productId,name,stockQuantity,reservedQuantity,soldQuantity FROM products
    WHERE productId IN (101,102) ORDER BY productId;
    ROLLBACK;

    SELECT 'Restored' AS phase,
        (SELECT COUNT(*) FROM orders WHERE orderId IN (v_cancel,v_order)) AS testOrders,
        (SELECT COUNT(*) FROM payments WHERE orderId IN (v_cancel,v_order)) AS testPayments,
        (SELECT COUNT(*) FROM shipments WHERE orderId IN (v_cancel,v_order)) AS testShipments,
        (SELECT COUNT(*) FROM carts c JOIN cart_items i ON c.cartId=i.cartId WHERE c.buyerId=3) AS cartLines;
    SELECT productId,name,stockQuantity,reservedQuantity,soldQuantity FROM products
    WHERE productId IN (101,102) ORDER BY productId;
END//
DELIMITER ;
SELECT '08_shipment loaded' AS result;
