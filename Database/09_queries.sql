SET NAMES utf8mb4;
USE bookstore;
DROP PROCEDURE IF EXISTS demoQueries;
DROP PROCEDURE IF EXISTS buyerOrders;
DROP PROCEDURE IF EXISTS sellerOrders;
DROP PROCEDURE IF EXISTS orderDetails;
DELIMITER //

CREATE PROCEDURE buyerOrders(IN p_buyer INT)
READS SQL DATA
SQL SECURITY INVOKER
BEGIN
    SELECT o.buyerId,o.orderId,s.storeName,o.totalAmount,o.status AS orderStatus,
           t.status AS paymentStatus,h.trackingNumber
    FROM orders o JOIN sellers s ON s.sellerId=o.sellerId
    LEFT JOIN payments t ON t.orderId=o.orderId
    LEFT JOIN shipments h ON h.orderId=o.orderId
    WHERE o.buyerId=p_buyer ORDER BY o.orderId DESC;
END//

CREATE PROCEDURE sellerOrders(IN p_seller INT)
READS SQL DATA
SQL SECURITY INVOKER
BEGIN
    SELECT o.sellerId,o.orderId,o.createdAt,o.buyerId,o.totalAmount,
           o.status AS orderStatus,h.trackingNumber
    FROM orders o LEFT JOIN shipments h ON h.orderId=o.orderId
    WHERE o.sellerId=p_seller ORDER BY o.orderId DESC;
END//

-- 依指定角色及帳號編號核對歸屬。訂購當時的品名與價格取自明細。
CREATE PROCEDURE orderDetails(IN p_role VARCHAR(16), IN p_user INT, IN p_order INT)
READS SQL DATA
SQL SECURITY INVOKER
BEGIN
    IF NOT EXISTS (
        SELECT 1 FROM orders o WHERE o.orderId=p_order
          AND ((p_role='Buyer' AND o.buyerId=p_user) OR (p_role='Seller' AND o.sellerId=p_user))
    ) THEN
        SELECT 'NotAllowed' AS result;
    ELSE
        SELECT o.orderId,o.createdAt,o.status AS orderStatus,o.totalAmount,
               t.status AS paymentStatus,t.transactionId,t.paidAt
        FROM orders o LEFT JOIN payments t ON t.orderId=o.orderId
        WHERE o.orderId=p_order;
        SELECT i.orderId,i.productId,i.productNameSnapshot AS bookName,i.quantity,i.unitPrice,
               i.quantity*i.unitPrice AS subtotal
        FROM order_items i WHERE i.orderId=p_order ORDER BY i.orderItemId;
        SELECT o.orderId,o.totalAmount,SUM(i.quantity*i.unitPrice) AS detailTotal,
               CASE WHEN SUM(i.quantity*i.unitPrice)=o.totalAmount THEN 'OK' ELSE 'Mismatch' END AS amountCheck
        FROM orders o JOIN order_items i ON i.orderId=o.orderId
        WHERE o.orderId=p_order GROUP BY o.orderId,o.totalAmount;
        SELECT o.orderId,h.status AS shipmentStatus,h.trackingNumber,h.shippedAt
        FROM orders o LEFT JOIN shipments h ON h.orderId=o.orderId WHERE o.orderId=p_order;
    END IF;
END//

CREATE PROCEDURE demoQueries()
SQL SECURITY INVOKER
BEGIN
    DECLARE v_first INT;
    DECLARE v_second INT;
    DECLARE v_result VARCHAR(32);
    DECLARE v_tracking VARCHAR(100);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    START TRANSACTION;
    IF NOT EXISTS(SELECT 1 FROM buyers WHERE buyerId=3 AND username='buyer01')
       OR EXISTS(SELECT 1 FROM carts c JOIN cart_items i ON i.cartId=c.cartId WHERE c.buyerId=3)
       OR (SELECT COUNT(*) FROM products WHERE isListed=1 AND
          ((productId=101 AND sellerId=1 AND stockQuantity-reservedQuantity>=2)
          OR (productId=102 AND sellerId=1 AND stockQuantity-reservedQuantity>=1)
          OR (productId=103 AND sellerId=2 AND stockQuantity-reservedQuantity>=1)))<>3 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Need buyer01 with empty cart and available seed books 101, 102, 103.';
    END IF;

    CALL addToCart(3,101,2);
    CALL addToCart(3,102,1);
    CALL addToCart(3,103,1);
    CALL checkoutCore06(3,JSON_ARRAY(101,102),v_result,v_first);
    IF v_result<>'Success' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='First checkout failed.'; END IF;
    CALL paymentCore07(3,v_first,TRUE,v_result);
    IF v_result<>'Success' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Payment failed.'; END IF;
    CALL shipmentCore08(1,v_first,v_result,v_tracking);
    IF v_result<>'Success' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Shipment failed.'; END IF;
    CALL checkoutCore06(3,JSON_ARRAY(103),v_result,v_second);
    IF v_result<>'Success' THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Second checkout failed.'; END IF;

    SELECT v_first AS shippedOrderId,v_second AS pendingOrderId;
    CALL buyerOrders(3);
    CALL sellerOrders(1);
    CALL sellerOrders(2);
    CALL orderDetails('Buyer',3,v_first);
    SELECT 'Seller 2 viewing seller 1 order' AS testCase,v_first AS orderId;
    CALL orderDetails('Seller',2,v_first);
    SELECT 'Buyer 2 viewing buyer 3 order' AS testCase,v_second AS orderId;
    CALL orderDetails('Buyer',2,v_second);

    ROLLBACK;
    SELECT 'Restored' AS phase,
        (SELECT COUNT(*) FROM orders WHERE orderId IN (v_first,v_second)) AS testOrders,
        (SELECT COUNT(*) FROM order_items WHERE orderId IN (v_first,v_second)) AS testItems,
        (SELECT COUNT(*) FROM payments WHERE orderId IN (v_first,v_second)) AS testPayments,
        (SELECT COUNT(*) FROM shipments WHERE orderId IN (v_first,v_second)) AS testShipments,
        (SELECT COUNT(*) FROM carts c JOIN cart_items i ON c.cartId=i.cartId WHERE c.buyerId=3) AS cartLines;
    SELECT productId,name,stockQuantity,reservedQuantity,soldQuantity
    FROM products WHERE productId IN (101,102,103) ORDER BY productId;
END//
DELIMITER ;
SELECT '09_queries loaded' AS result;
