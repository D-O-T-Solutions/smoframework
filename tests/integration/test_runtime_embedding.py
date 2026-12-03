#!/usr/bin/env python3
"""Exercise the compiled experimental in-process runtime consumer."""

import argparse
import json
import os
import subprocess
import unittest


class RuntimeEmbeddingTests(unittest.TestCase):
    binary = ""

    def run_consumer(self, *arguments):
        return subprocess.run(
            [self.binary, *arguments], capture_output=True, text=True, encoding="utf-8", check=False
        )

    def check_observability(self, document, calls):
        self.assertEqual(document["contract_calls"], calls)
        samples = [line for line in document["metrics"].splitlines() if line and not line.startswith("#")]
        self.assertEqual(samples, [f"smo_demo_contract_calls_total {calls}"])
        self.assertIs(document["health"]["healthy"], True)
        self.assertEqual(
            document["health"]["checks"], [{"name": "demo_contract_registered", "healthy": True}]
        )

    def test_echo_payloads_and_fresh_processes(self):
        messages = ["hello", "", 'quoted "text" and \\ slash', "line\nbreak\tand\rcarriage\x01", "hello"]
        if os.name != "nt":
            messages.append("Xin chào — 世界")
        for message in messages:
            with self.subTest(message=repr(message)):
                result = self.run_consumer("--message", message)
                self.assertEqual(result.returncode, 0, result.stderr)
                document = json.loads(result.stdout)
                self.assertEqual(document["status"], "success")
                self.assertEqual(document["contract_id"], "demo.echo")
                self.assertTrue(document["execution_id"])
                self.assertEqual(document["output"], message)
                self.check_observability(document, 1)

    def test_default_request(self):
        result = self.run_consumer()
        self.assertEqual(result.returncode, 0, result.stderr)
        document = json.loads(result.stdout)
        self.assertEqual(document["status"], "success")
        self.assertTrue(document["output"])
        self.assertTrue(document["execution_id"])
        self.check_observability(document, 1)

    def test_unknown_contract_returns_json_error_without_invocation(self):
        contract = 'missing."contract\\example'
        result = self.run_consumer("--contract", contract, "--message", "unused")
        self.assertNotEqual(result.returncode, 0)
        document = json.loads(result.stdout)
        self.assertEqual(document["status"], "error")
        self.assertEqual(document["contract_id"], contract)
        self.assertEqual(document["execution_id"], "")
        self.assertEqual(document["output"], "")
        self.assertIn(contract, document["diagnostic"])
        self.check_observability(document, 0)

    def test_invalid_options_report_usage(self):
        for arguments in [("--unknown",), ("--message",), ("--contract",)]:
            with self.subTest(arguments=arguments):
                result = self.run_consumer(*arguments)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Usage:", result.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True)
    arguments = parser.parse_args()
    RuntimeEmbeddingTests.binary = os.path.abspath(arguments.binary)
    unittest.main(argv=[__file__])
