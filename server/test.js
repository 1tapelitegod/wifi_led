const axios = require('axios');

async function runTest() {
    try {
        let res = await axios.post('http://localhost:3000/api/create-transaction', {
            price: 2500,
            duration_seconds: 10
        });
        
        let code = res.data.transCode;
        console.log("Ma giao dich:", code);

        // setTimeout(async () => {
        //     await axios.post('http://localhost:3000/api/webhook/bank', {
        //         amount: 2500,
        //         description: "Khach hang thanh toan " + code
        //     });
        // }, 2000);

    } catch (error) {
        console.log("Loi:", error.message);
    }
}

runTest();